// What does not need a device: the contents of the buffer are in the GPU tests.
#include "FakeBuffer.h"
#include "FakeRendererContext.h"
#include "MaterialBuilder.h"
#include "Material/IMaterialPass.h"
#include "Material/MaterialLibrary.h"
#include "Material/MaterialPrograms.h"
#include "Resources/TextureResources.h"
#include "ShaderTypes/MaterialBlockHeader.h"
#include "TestMaterialShaders.h"

#include "../RealityCore/MemoryLogSink.h"
#include "../RealityCore/ScopedLogSink.h"

#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Material/MaterialLayout.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityRenderCore/Shaders/GeneratedShaderSource.h>
#include <RealityRenderCore/Shaders/ShaderDirectory.h>
#include <RealityRenderer/Scene/MaterialParameterChange.h>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace reality::core;
using namespace reality::renderer;

namespace
{

// All its pipelines have the status that the test says.
struct StatusPass final : IMaterialPass
{
    using Status = reality::rendercore::PipelineStatus;

    void AddProgram(MaterialProgramId, const MaterialProgram&, reality::rendercore::PipelineUrgency) override {}
    void RaiseProgram(MaterialProgramId, reality::rendercore::PipelineUrgency) override {}
    Status GetProgramStatus(MaterialProgramId) const override { return status; }
    Status GetMeshletStatus(MaterialProgramId) const override { return Status::Ready; }

    Status status = Status::Ready;
};

struct MaterialFixture
{
    StatusPass pass;
    reality::rendercore::ShaderDirectory noFiles{{}};
    reality::rendercore::GeneratedShaderSource generated{noFiles, "Generated/"};
    FakeRendererContext context;
    TextureResources textures{context.Get()};
    MaterialShaderRegistry registry;
    std::unique_ptr<MaterialPrograms> programs;
    std::unique_ptr<MaterialLibrary> library;
    std::shared_ptr<MemoryLogSink> log = std::make_shared<MemoryLogSink>();
    ScopedLogSink scopedLog{log};

    explicit MaterialFixture(const MaterialShaderDesc* extraShader = nullptr)
    {
        CoreMaterialShaders::Register(registry);
        TestMaterialShaders::Register(registry);
        if (extraShader != nullptr)
        {
            REQUIRE(registry.AddShader(*extraShader));
        }
        registry.Freeze();
        IMaterialPass* const passes[] = {&pass};
        programs = MaterialPrograms::Create(registry, passes);
        REQUIRE(programs);
        library = MaterialLibrary::Create(context.Get(), registry, *programs, generated, context.GetUploader());
        REQUIRE(library);
    }

    // The bytes of the buffer.
    template <class T>
    T Read(std::uint64_t id, std::uint32_t offset) const
    {
        const std::vector<std::byte>& bytes = static_cast<const FakeBuffer*>(library->GetBuffer())->bytes;
        const std::size_t first = std::size_t{library->Find(AssetId{id}).block} * MaterialLayout::kBlockAlignment;
        REQUIRE(first + offset + sizeof(T) <= bytes.size());
        T value{};
        std::memcpy(&value, bytes.data() + first + offset, sizeof(T));
        return value;
    }

    bool Load(std::uint64_t id, const MaterialBuilder& builder)
    {
        const AssetBuffer file = AssetImage::ToBuffer(builder.Build());
        MaterialView view;
        REQUIRE(MaterialView::Open(file.GetBytes(), view) == AssetReadResult::Success);
        return library->Load(AssetId{id}, view, textures);
    }

    void Upload()
    {
        REQUIRE(library->Upload(context.GetUploader()));
        REQUIRE(context.GetUploader().Submit());
    }

    void Change(std::uint64_t id, const char* name, float value,
                MaterialParameterType type = MaterialParameterType::Float)
    {
        library->ChangeParameter({AssetId{id}, name, type, {value, value, value, value}});
    }

    void Reset(std::uint64_t id, const char* name)
    {
        MaterialParameterChange change{AssetId{id}, name};
        change.isReset = true;
        library->ChangeParameter(change);
    }
};

} // namespace

TEST_CASE("MaterialLibrary: what is not there is the default material")
{
    MaterialFixture f;
    for (const std::uint64_t id : {std::uint64_t{0}, std::uint64_t{7}})
    {
        const MaterialInstance material = f.library->Find(AssetId{id});
        CHECK(material.block == 0);
        CHECK(material.blendMode == MaterialBlendMode::Opaque);
        CHECK_FALSE(material.isTwoSided);
    }
    CHECK(f.library->GetCount() == 0);
    f.library->Release(AssetId{7});
}

TEST_CASE("MaterialLibrary: blend mode, sides, and nothing to say of a normal material")
{
    MaterialFixture f;
    REQUIRE(f.Load(1, MaterialBuilder().Blend(MaterialBlendMode::Masked).Parameter("RoughnessFactor", {0.5f})));
    REQUIRE(f.Load(2, MaterialBuilder().TwoSided()));
    REQUIRE(f.Load(3, MaterialBuilder().Blend(MaterialBlendMode::Blend)));
    CHECK(f.log->m_entries.empty());
    CHECK(f.library->Find(AssetId{1}).blendMode == MaterialBlendMode::Masked);
    CHECK_FALSE(f.library->Find(AssetId{1}).isTwoSided);
    CHECK(f.library->Find(AssetId{2}).isTwoSided);
    CHECK(f.library->Find(AssetId{1}).block != f.library->Find(AssetId{2}).block);
    CHECK(f.library->Find(AssetId{3}).blendMode == MaterialBlendMode::Blend);
    CHECK(f.library->GetCount() == 3);
}

TEST_CASE("MaterialLibrary: what is replaced is drawn until the program of the new one is ready, a master and its instances")
{
    MaterialShaderDesc shader = TestMaterialShaders::MakeStripes();
    shader.m_name = "Test_Options";
    shader.m_options[0].m_valueCount = 4;
    MaterialFixture f(&shader);
    const auto replace = [&f](std::uint32_t option, float opacity) {
        f.library->BeginReplacement(AssetId{2});
        f.library->BeginReplacement(AssetId{1});
        const MaterialBuilder file =
            MaterialBuilder("Test_Options").Option("MATERIAL_STRIPES", option).Parameter("Opacity", {opacity});
        REQUIRE(f.Load(1, file));
        REQUIRE(f.Load(2, MaterialBuilder("Test_Options").Parent(AssetId{1})));
        f.Upload();
        f.programs->Update();
        return f.library->FinishReplacements();
    };
    const std::uint32_t opacity = MaterialLayout(shader).GetParameterOffset(1);
    replace(0, 0.25f);
    const MaterialInstance master = f.library->Find(AssetId{1});
    const MaterialInstance instance = f.library->Find(AssetId{2});

    f.pass.status = StatusPass::Status::Pending;
    for (const std::uint32_t option : {2u, 3u}) // The second one arrives while the first one waits.
    {
        CHECK_FALSE(replace(option, 0.5f));
        CHECK(f.library->IsReplacing());
        CHECK(f.library->Find(AssetId{1}).program == master.program);
        CHECK(f.library->Find(AssetId{1}).block == master.block);
        CHECK(f.library->Find(AssetId{2}).block == instance.block);
        CHECK(f.Read<float>(2, opacity) == 0.25f);
    }
    f.Change(1, "Opacity", 0.75f); // The game goes on changing it.
    f.Upload();
    CHECK(f.Read<float>(2, opacity) == 0.75f);

    f.pass.status = StatusPass::Status::Ready;
    f.programs->Update();
    CHECK(f.library->FinishReplacements());
    CHECK_FALSE(f.library->IsReplacing());
    CHECK(f.library->Find(AssetId{1}).program != master.program);
    CHECK(f.library->Find(AssetId{2}).program == f.library->Find(AssetId{1}).program);
    CHECK(f.Read<float>(2, opacity) == 0.75f);
    CHECK_FALSE(replace(3, 0.5f)); // With its program ready there is nothing to wait for.
    CHECK_FALSE(f.library->IsReplacing());
    CHECK(f.Read<float>(2, opacity) == 0.5f);
}

TEST_CASE("MaterialLibrary: another shader is rejected")
{
    MaterialFixture f;
    CHECK_FALSE(f.Load(1, MaterialBuilder("Core_Glass")));
    CHECK(f.library->GetCount() == 0);
    CHECK(f.library->Find(AssetId{1}).block == 0);
    REQUIRE(f.log->m_entries.size() == 1);
    CHECK(f.log->m_entries[0].m_message.find("Core_Glass") != std::string::npos);
}

TEST_CASE("MaterialLibrary: unknown names and other types are ignored with a warning")
{
    MaterialFixture f;
    REQUIRE(f.Load(1, MaterialBuilder()
                          .Parameter("BaseColorFactor", {1.0f, 1.0f, 1.0f})
                          .Parameter("Fuzz", {1.0f})
                          .Parameter("MetallicFactor", {0.0f})
                          .Texture("NormalTexture", AssetId{50})
                          .Texture("ZebraTexture", AssetId{51})));
    CHECK(f.library->Find(AssetId{1}).block != 0);
    REQUIRE(f.log->m_entries.size() == 1);
    const MemoryLogSink::Entry& entry = f.log->m_entries[0];
    CHECK(entry.m_level == LogLevel::Warning);
    CHECK(entry.m_message.find("BaseColorFactor, Fuzz, ZebraTexture") != std::string::npos);
    CHECK(entry.m_message.find("Metallic") == std::string::npos);
}

TEST_CASE("MaterialLibrary: a block is free as soon as its material is released, and they grow without limit")
{
    MaterialFixture f;
    REQUIRE(f.Load(1, MaterialBuilder()));
    REQUIRE(f.Load(2, MaterialBuilder()));
    const std::uint32_t block = f.library->Find(AssetId{1}).block;
    f.library->Release(AssetId{1});
    CHECK(f.library->Find(AssetId{1}).block == 0);
    REQUIRE(f.Load(3, MaterialBuilder()));
    CHECK(f.library->Find(AssetId{3}).block == block);

    std::set<std::uint32_t> blocks;
    for (std::uint64_t id = 10; id < 1010; ++id)
    {
        REQUIRE(f.Load(id, MaterialBuilder()));
        blocks.insert(f.library->Find(AssetId{id}).block);
    }
    CHECK(blocks.size() == 1000);
    CHECK_FALSE(blocks.contains(0));
    CHECK_FALSE(blocks.contains(block));
    CHECK(f.library->GetCount() == 1002);
}

TEST_CASE("MaterialLibrary: the block of a shader that the renderer does not know, and its program")
{
    MaterialFixture f;
    REQUIRE(f.Load(1, MaterialBuilder(TestMaterialShaders::kFlat)
                          .Blend(MaterialBlendMode::Masked)
                          .TwoSided()
                          .Parameter("Color", {0.25f, 0.5f, 0.75f})));
    REQUIRE(f.Load(2, MaterialBuilder(TestMaterialShaders::kStripes).Parameter("StripeCount", {8.0f})));
    REQUIRE(f.Load(3, MaterialBuilder(TestMaterialShaders::kStripes)));
    REQUIRE(f.Load(4, MaterialBuilder(TestMaterialShaders::kPlain)));
    REQUIRE(f.library->Upload(f.context.GetUploader()));
    REQUIRE(f.log->m_entries.size() == 1); // It is masked, and its shader does not say how the rays see it.
    CHECK(f.log->m_entries[0].m_level == LogLevel::Warning);
    CHECK(f.log->m_entries[0].m_message.find("without holes") != std::string::npos);

    const auto header = f.Read<MaterialBlockHeader>(1, 0);
    CHECK(header.rayColor.value == 0);
    CHECK(header.flags == (MaterialBlockHeader::kFlagMasked | MaterialBlockHeader::kFlagTwoSided));
    CHECK(header.alphaCutoff == 0.5f);
    CHECK(header.shadingModel == 1);
    CHECK(f.Read<float>(1, 16) == 0.25f);
    CHECK(f.Read<float>(1, 24) == 0.75f);
    CHECK(f.Read<float>(1, 28) == 1.0f); // Opacity, by default.
    CHECK(f.Read<MaterialBlockHeader>(2, 0).shadingModel == 0);
    CHECK(f.Read<float>(2, 32) == 8.0f);
    CHECK(f.Read<float>(3, 32) == 2.0f);
    CHECK(f.Read<std::uint32_t>(3, 36) == 0);

    CHECK(f.library->Find(AssetId{2}).program == f.library->Find(AssetId{3}).program);
    CHECK(f.library->Find(AssetId{2}).program != f.library->Find(AssetId{4}).program);
    CHECK(f.library->Find(AssetId{1}).program != f.library->Find(AssetId{2}).program);
}

TEST_CASE("MaterialLibrary: where the rays find the color, in every material, and one warning if they cannot")
{
    MaterialFixture f;
    REQUIRE(f.Load(1, MaterialBuilder().Blend(MaterialBlendMode::Masked)));
    REQUIRE(f.Load(2, MaterialBuilder().Parent(AssetId{1}).Blend(MaterialBlendMode::Masked)));
    REQUIRE(f.Load(3, MaterialBuilder(TestMaterialShaders::kFlat))); // Opaque: nothing to say.
    f.Upload();
    CHECK(f.log->m_entries.empty());
    // BaseColorFactor is the first parameter, and BaseColorTexture goes after all of them.
    CHECK(f.Read<MaterialBlockHeader>(1, 0).rayColor.value == MaterialRayColor::Make(16, 64).value);
    CHECK(f.Read<MaterialBlockHeader>(2, 0).rayColor.value == MaterialRayColor::Make(16, 64).value);
    CHECK(f.Read<MaterialBlockHeader>(3, 0).rayColor.value == 0);

    const MaterialBuilder flat = MaterialBuilder(TestMaterialShaders::kFlat).Blend(MaterialBlendMode::Masked);
    REQUIRE(f.Load(4, flat));
    REQUIRE(f.Load(5, MaterialBuilder(TestMaterialShaders::kFlat).Blend(MaterialBlendMode::Masked).Parent(AssetId{4})));
    CHECK(f.log->m_entries.size() == 1); // Of the master.
}

TEST_CASE("MaterialLibrary: a ray color that is too far in the block is none at all")
{
    MaterialShaderDesc shader = TestMaterialShaders::MakeFlat();
    shader.m_name = "Test_Huge";
    shader.m_parameters = {{"Tint", MaterialParameterType::Float4, {1.0f, 1.0f, 1.0f, 1.0f}}};
    for (int i = 0; i < 4096; ++i)
    {
        shader.m_parameters.push_back({"Unused" + std::to_string(i), MaterialParameterType::Float4, {}});
    }
    shader.m_textures = {{"Color", MaterialTextureUsage::Color, {1.0f, 1.0f, 1.0f, 1.0f}}};
    shader.m_rayColorFactor = "Tint";
    shader.m_rayColorTexture = "Color";
    MaterialFixture f(&shader);
    REQUIRE(f.Load(1, MaterialBuilder("Test_Huge").Blend(MaterialBlendMode::Masked)));
    f.Upload();
    CHECK(f.Read<MaterialBlockHeader>(1, 0).rayColor.value == 0);
    REQUIRE(f.log->m_entries.size() == 1);
    CHECK(f.log->m_entries[0].m_message.find("65535") != std::string::npos);
}

TEST_CASE("MaterialLibrary: what cannot blend is opaque, with a warning")
{
    MaterialFixture f;
    REQUIRE(f.Load(1, MaterialBuilder(TestMaterialShaders::kFlat).Blend(MaterialBlendMode::Blend)));
    CHECK(f.library->Find(AssetId{1}).blendMode == MaterialBlendMode::Opaque);
    REQUIRE(f.log->m_entries.size() == 1);
    CHECK(f.log->m_entries[0].m_level == LogLevel::Warning);
    CHECK(f.log->m_entries[0].m_message.find(TestMaterialShaders::kFlat) != std::string::npos);
}

TEST_CASE("MaterialLibrary: blocks of different sizes reuse the released ones and keep their contents as it grows")
{
    MaterialFixture f;
    const auto load = [&f](std::uint64_t id) {
        const auto value = static_cast<float>(id);
        REQUIRE(f.Load(id, id % 2 == 0 ? MaterialBuilder().Parameter("MetallicFactor", {value})
                                       : MaterialBuilder(TestMaterialShaders::kFlat).Parameter("Opacity", {value})));
    };
    std::set<std::uint64_t> ids;
    for (std::uint64_t id = 1; id <= 1500; ++id)
    {
        load(id);
        ids.insert(id);
        if (id % 3 == 0)
        {
            f.library->Release(AssetId{id - 1}); // Sometimes before it was uploaded.
            ids.erase(id - 1);
        }
        if (id % 50 == 0)
        {
            REQUIRE(f.library->Upload(f.context.GetUploader()));
            REQUIRE(f.context.GetUploader().Submit());
        }
    }
    REQUIRE(f.library->Upload(f.context.GetUploader()));
    std::uint32_t wrongCount = 0;
    for (const std::uint64_t id : ids)
    {
        wrongCount += f.Read<float>(id, id % 2 == 0 ? 32 : 28) == static_cast<float>(id) ? 0u : 1u;
    }
    CHECK(wrongCount == 0);
}

TEST_CASE("MaterialLibrary: an instance has what its master has, except what it gives")
{
    constexpr std::uint32_t kMetallic = 32; // Offsets in the block of Core_PBR.
    constexpr std::uint32_t kRoughness = 36;
    MaterialFixture f;
    REQUIRE(f.Load(1, MaterialBuilder()
                          .Blend(MaterialBlendMode::Masked)
                          .TwoSided()
                          .AlphaCutoff(0.25f)
                          .Parameter("MetallicFactor", {0.75f})
                          .Parameter("RoughnessFactor", {0.5f})));
    REQUIRE(f.Load(2, MaterialBuilder()
                          .Parent(AssetId{1})
                          .Blend(MaterialBlendMode::Masked)
                          .TwoSided()
                          .AlphaCutoff(0.625f)
                          .Parameter("RoughnessFactor", {0.125f})));
    f.Upload();
    CHECK(f.log->m_entries.empty());
    const MaterialInstance master = f.library->Find(AssetId{1});
    const MaterialInstance instance = f.library->Find(AssetId{2});
    CHECK(instance.block != master.block);
    CHECK(instance.program == master.program);
    CHECK(instance.blendMode == MaterialBlendMode::Masked);
    CHECK(instance.isTwoSided);
    const auto header = f.Read<MaterialBlockHeader>(2, 0);
    CHECK(header.flags == f.Read<MaterialBlockHeader>(1, 0).flags);
    CHECK(header.alphaCutoff == 0.625f);
    CHECK(f.Read<MaterialBlockHeader>(1, 0).alphaCutoff == 0.25f);
    CHECK(f.Read<float>(2, kMetallic) == 0.75f);
    CHECK(f.Read<float>(2, kRoughness) == 0.125f);
    CHECK(f.Read<float>(1, kRoughness) == 0.5f);
}

TEST_CASE("MaterialLibrary: what is static in an instance is that of its master, with a warning")
{
    MaterialFixture f;
    REQUIRE(f.Load(1, MaterialBuilder(TestMaterialShaders::kStripes).Option("MATERIAL_STRIPES", 0)));
    REQUIRE(f.Load(2, MaterialBuilder().Parent(AssetId{1}).Blend(MaterialBlendMode::Blend).TwoSided()));
    REQUIRE(f.log->m_entries.size() == 1);
    CHECK(f.log->m_entries[0].m_level == LogLevel::Warning);
    CHECK(f.library->Find(AssetId{2}).program == f.library->Find(AssetId{1}).program);
    CHECK(f.library->Find(AssetId{2}).blendMode == MaterialBlendMode::Opaque);
    CHECK_FALSE(f.library->Find(AssetId{2}).isTwoSided);
}

TEST_CASE("MaterialLibrary: a parent that is not there, or is an instance, is rejected")
{
    MaterialFixture f;
    CHECK_FALSE(f.Load(1, MaterialBuilder().Parent(AssetId{9})));
    REQUIRE(f.Load(2, MaterialBuilder()));
    REQUIRE(f.Load(3, MaterialBuilder().Parent(AssetId{2})));
    CHECK_FALSE(f.Load(4, MaterialBuilder().Parent(AssetId{3})));
    CHECK(f.library->GetCount() == 2);
    CHECK(f.library->Find(AssetId{4}).block == 0);
    REQUIRE(f.log->m_entries.size() == 2);
    CHECK(f.log->m_entries[0].m_message.find("is not loaded") != std::string::npos);
    CHECK(f.log->m_entries[1].m_message.find("is not a master") != std::string::npos);
}

TEST_CASE("MaterialLibrary: the options of a master choose its program")
{
    MaterialFixture f;
    REQUIRE(f.Load(1, MaterialBuilder(TestMaterialShaders::kStripes)));
    REQUIRE(f.Load(2, MaterialBuilder(TestMaterialShaders::kStripes).Option("MATERIAL_STRIPES", 0)));
    REQUIRE(f.Load(3, MaterialBuilder(TestMaterialShaders::kPlain)));
    CHECK(f.log->m_entries.empty());
    CHECK(f.library->Find(AssetId{2}).program != f.library->Find(AssetId{1}).program);
    CHECK(f.library->Find(AssetId{2}).program == f.library->Find(AssetId{3}).program);

    REQUIRE(f.Load(4, MaterialBuilder(TestMaterialShaders::kStripes)
                          .Option("MATERIAL_OTHER", 1)
                          .Option("MATERIAL_STRIPES", 2)));
    CHECK(f.library->Find(AssetId{4}).program == f.library->Find(AssetId{1}).program);
    REQUIRE(f.log->m_entries.size() == 1);
    CHECK(f.log->m_entries[0].m_message.find("MATERIAL_OTHER, MATERIAL_STRIPES") != std::string::npos);
}

TEST_CASE("MaterialLibrary: 1000 instances have their own values and no program of their own")
{
    MaterialFixture f;
    REQUIRE(f.Load(1, MaterialBuilder().Parameter("MetallicFactor", {0.5f})));
    const std::uint32_t programs = f.programs->GetCount();
    std::set<std::uint32_t> blocks;
    for (std::uint64_t id = 10; id < 1010; ++id)
    {
        REQUIRE(f.Load(id, MaterialBuilder().Parent(AssetId{1}).Parameter("RoughnessFactor",
                                                                         {static_cast<float>(id)})));
        blocks.insert(f.library->Find(AssetId{id}).block);
    }
    f.Upload();
    CHECK(blocks.size() == 1000);
    CHECK(f.programs->GetCount() == programs);
    std::uint32_t wrongCount = 0;
    for (std::uint64_t id = 10; id < 1010; ++id)
    {
        const bool isRight = f.Read<float>(id, 36) == static_cast<float>(id) && f.Read<float>(id, 32) == 0.5f
            && f.library->Find(AssetId{id}).program == f.library->Find(AssetId{1}).program;
        wrongCount += isRight ? 0u : 1u;
    }
    CHECK(wrongCount == 0);

    f.Change(1, "MetallicFactor", 0.25f);
    f.Upload();
    for (std::uint64_t id = 10; id < 1010; ++id)
    {
        wrongCount += f.Read<float>(id, 32) == 0.25f ? 0u : 1u;
    }
    CHECK(wrongCount == 0);
    CHECK(f.programs->GetCount() == programs);
}

TEST_CASE("MaterialLibrary: changes of parameters, seen by the instances that do not have their own value")
{
    constexpr std::uint32_t kRoughness = 36;
    MaterialFixture f;
    REQUIRE(f.Load(1, MaterialBuilder().Parameter("RoughnessFactor", {0.5f})));
    REQUIRE(f.Load(2, MaterialBuilder().Parent(AssetId{1})));
    REQUIRE(f.Load(3, MaterialBuilder().Parent(AssetId{1}).Parameter("RoughnessFactor", {0.75f})));
    f.Upload();
    const auto check = [&f](float master, float following, float own) {
        f.Upload();
        CHECK(f.Read<float>(1, kRoughness) == master);
        CHECK(f.Read<float>(2, kRoughness) == following);
        CHECK(f.Read<float>(3, kRoughness) == own);
    };
    const std::uint32_t block = f.library->Find(AssetId{2}).block;
    f.Change(1, "RoughnessFactor", 0.25f);
    check(0.25f, 0.25f, 0.75f);
    f.Change(2, "RoughnessFactor", 0.125f);
    f.Change(3, "RoughnessFactor", 1.0f);
    check(0.25f, 0.125f, 1.0f);
    f.Change(1, "RoughnessFactor", 0.375f);
    check(0.375f, 0.125f, 1.0f);
    CHECK(f.library->Find(AssetId{2}).block == block);

    // One that is loaded later has the values of now.
    REQUIRE(f.Load(4, MaterialBuilder().Parent(AssetId{1})));
    f.Upload();
    CHECK(f.Read<float>(4, kRoughness) == 0.375f);

    f.Reset(2, "RoughnessFactor");
    f.Reset(3, "RoughnessFactor");
    check(0.375f, 0.375f, 0.75f);
    f.Reset(1, "RoughnessFactor");
    check(0.5f, 0.5f, 0.75f);
    CHECK(f.Read<float>(4, kRoughness) == 0.5f);
    CHECK(f.log->m_entries.empty());

    // Loaded again, it is the one of the file.
    f.Change(3, "RoughnessFactor", 0.0f);
    f.library->Release(AssetId{3});
    REQUIRE(f.Load(3, MaterialBuilder().Parent(AssetId{1}).Parameter("RoughnessFactor", {0.75f})));
    check(0.5f, 0.5f, 0.75f);
    f.library->Release(AssetId{2});
    f.library->Release(AssetId{3});
    f.library->Release(AssetId{4});
    f.library->Release(AssetId{1});
    CHECK(f.library->GetCount() == 0);
}

TEST_CASE("MaterialLibrary: the changes of the holes are counted")
{
    MaterialFixture f;
    REQUIRE(f.Load(1, MaterialBuilder()));
    REQUIRE(f.Load(2, MaterialBuilder().Blend(MaterialBlendMode::Masked)));
    REQUIRE(f.Load(3, MaterialBuilder().Parent(AssetId{2})));
    const std::uint32_t version = f.library->GetMaskVersion();
    f.Change(1, "RoughnessFactor", 0.25f);
    f.Change(2, "NoSuchParameter", 0.25f);
    CHECK(f.library->GetMaskVersion() == version);
    f.Change(2, "RoughnessFactor", 0.25f);
    CHECK(f.library->GetMaskVersion() == version + 1);
    f.Change(3, "RoughnessFactor", 0.5f);
    CHECK(f.library->GetMaskVersion() == version + 2);
    f.Reset(3, "RoughnessFactor");
    CHECK(f.library->GetMaskVersion() == version + 3);
}

TEST_CASE("MaterialLibrary: a change that the shader does not have is ignored, and logged once")
{
    MaterialFixture f;
    REQUIRE(f.Load(1, MaterialBuilder()));
    for (int i = 0; i < 3; ++i)
    {
        f.Change(1, "Fuzz", 0.5f);
        f.Change(1, "MetallicFactor", 0.5f, MaterialParameterType::Float3);
        f.Change(7, "MetallicFactor", 0.5f); // Not there.
    }
    f.Upload();
    CHECK(f.Read<float>(1, 32) == 1.0f);
    CHECK(f.log->m_entries.size() == 2);
}
