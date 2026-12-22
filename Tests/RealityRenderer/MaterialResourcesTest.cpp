// What does not need a device: the contents of the buffer are in the GPU tests.
#include "FakeRendererContext.h"
#include "MaterialBuilder.h"
#include "Resources/MaterialResources.h"
#include "Resources/TextureResources.h"

#include "../RealityCore/MemoryLogSink.h"
#include "../RealityCore/ScopedLogSink.h"

#include <RealityCore/Assets/MaterialView.h>

#include <doctest/doctest.h>

#include <memory>
#include <set>
#include <string>

using namespace reality::core;
using namespace reality::renderer;

namespace
{

struct MaterialFixture
{
    FakeRendererContext context;
    TextureResources textures{context.Get()};
    MaterialResources materials{context.Get()};
    std::shared_ptr<MemoryLogSink> log = std::make_shared<MemoryLogSink>();
    ScopedLogSink scopedLog{log};

    bool Load(std::uint64_t id, const MaterialBuilder& builder)
    {
        const AssetBuffer file = AssetImage::ToBuffer(builder.Build());
        MaterialView view;
        REQUIRE(MaterialView::Open(file.GetBytes(), view) == AssetReadResult::Success);
        return materials.Load(AssetId{id}, view, textures);
    }
};

} // namespace

TEST_CASE("MaterialResources: what is not there is the default material")
{
    MaterialFixture f;
    for (const std::uint64_t id : {std::uint64_t{0}, std::uint64_t{7}})
    {
        const GpuMaterial material = f.materials.Find(AssetId{id});
        CHECK(material.index == 0);
        CHECK(material.blendMode == MaterialBlendMode::Opaque);
        CHECK_FALSE(material.isTwoSided);
    }
    CHECK(f.materials.GetCount() == 0);
    f.materials.Release(AssetId{7});
}

TEST_CASE("MaterialResources: blend mode, sides, and nothing to say of a normal material")
{
    MaterialFixture f;
    REQUIRE(f.Load(1, MaterialBuilder().Blend(MaterialBlendMode::Masked).Parameter("RoughnessFactor", {0.5f})));
    REQUIRE(f.Load(2, MaterialBuilder().TwoSided()));
    CHECK(f.log->m_entries.empty());
    CHECK(f.materials.Find(AssetId{1}).blendMode == MaterialBlendMode::Masked);
    CHECK_FALSE(f.materials.Find(AssetId{1}).isTwoSided);
    CHECK(f.materials.Find(AssetId{2}).isTwoSided);
    CHECK(f.materials.Find(AssetId{1}).index != f.materials.Find(AssetId{2}).index);
    CHECK(f.materials.GetCount() == 2);

    // Kept, with a warning.
    REQUIRE(f.Load(3, MaterialBuilder().Blend(MaterialBlendMode::Blend)));
    CHECK(f.materials.Find(AssetId{3}).blendMode == MaterialBlendMode::Blend);
    REQUIRE(f.log->m_entries.size() == 1);
    CHECK(f.log->m_entries[0].m_level == LogLevel::Warning);
}

TEST_CASE("MaterialResources: another shader is rejected")
{
    MaterialFixture f;
    CHECK_FALSE(f.Load(1, MaterialBuilder("Core_Glass")));
    CHECK(f.materials.GetCount() == 0);
    CHECK(f.materials.Find(AssetId{1}).index == 0);
    REQUIRE(f.log->m_entries.size() == 1);
    CHECK(f.log->m_entries[0].m_message.find("Core_Glass") != std::string::npos);
}

TEST_CASE("MaterialResources: unknown names and other types are ignored with a warning")
{
    MaterialFixture f;
    REQUIRE(f.Load(1, MaterialBuilder()
                          .Parameter("BaseColorFactor", {1.0f, 1.0f, 1.0f})
                          .Parameter("Fuzz", {1.0f})
                          .Parameter("MetallicFactor", {0.0f})
                          .Texture("NormalTexture", AssetId{50})
                          .Texture("ZebraTexture", AssetId{51})));
    CHECK(f.materials.Find(AssetId{1}).index != 0);
    REQUIRE(f.log->m_entries.size() == 1);
    const MemoryLogSink::Entry& entry = f.log->m_entries[0];
    CHECK(entry.m_level == LogLevel::Warning);
    CHECK(entry.m_message.find("BaseColorFactor, Fuzz, ZebraTexture") != std::string::npos);
    CHECK(entry.m_message.find("Metallic") == std::string::npos);
}

TEST_CASE("MaterialResources: an index is free as soon as its material is released, and they grow without limit")
{
    MaterialFixture f;
    REQUIRE(f.Load(1, MaterialBuilder()));
    REQUIRE(f.Load(2, MaterialBuilder()));
    const std::uint32_t index = f.materials.Find(AssetId{1}).index;
    f.materials.Release(AssetId{1});
    CHECK(f.materials.Find(AssetId{1}).index == 0);
    REQUIRE(f.Load(3, MaterialBuilder()));
    CHECK(f.materials.Find(AssetId{3}).index == index);

    std::set<std::uint32_t> indices;
    for (std::uint64_t id = 10; id < 1010; ++id)
    {
        REQUIRE(f.Load(id, MaterialBuilder()));
        indices.insert(f.materials.Find(AssetId{id}).index);
    }
    CHECK(indices.size() == 1000);
    CHECK_FALSE(indices.contains(0));
    CHECK_FALSE(indices.contains(index));
    CHECK(f.materials.GetCount() == 1002);
}
