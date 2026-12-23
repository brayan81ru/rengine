// What does not need a device: the contents of the buffer are in the GPU tests.
#include "FakeBuffer.h"
#include "FakeRendererContext.h"
#include "MaterialBuilder.h"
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

struct MaterialFixture
{
    FakeRendererContext context;
    TextureResources textures{context.Get()};
    MaterialShaderRegistry registry;
    std::unique_ptr<MaterialPrograms> programs;
    std::unique_ptr<MaterialLibrary> library;
    std::shared_ptr<MemoryLogSink> log = std::make_shared<MemoryLogSink>();
    ScopedLogSink scopedLog{log};

    MaterialFixture()
    {
        CoreMaterialShaders::Register(registry);
        TestMaterialShaders::Register(registry);
        registry.Freeze();
        programs = MaterialPrograms::Create(registry, {});
        REQUIRE(programs);
        library = MaterialLibrary::Create(context.Get(), registry, *programs, context.GetUploader());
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
    CHECK(f.log->m_entries.empty());

    const auto header = f.Read<MaterialBlockHeader>(1, 0);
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
