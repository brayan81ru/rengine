#include "UI/UiDrawList.h"

#include "FakeRendererContext.h"
#include "Resources/TextureResources.h"
#include "UiFont.h"

#include "../RealityCore/AllocationCounter.h"
#include "../RealityCore/TestAssets.h"

#include <RealityCore/Assets/TextureView.h>
#include <RealityRenderer/UI/TextLayout.h>
#include <RealityRenderer/UI/UiProxy.h>

#include <doctest/doctest.h>

#include <cstddef>
#include <limits>
#include <vector>

using namespace reality::core;
using namespace reality::renderer;

namespace
{

constexpr AssetId kIcon{1};
constexpr AssetId kAtlas{2};
constexpr AssetId kVolume{3};
constexpr AssetId kMissing{4};

struct ListFixture
{
    FakeRendererContext context;
    TextureResources textures{context.Get()};
    UiFont font{kAtlas};
    UiProxy ui;
    UiDrawList list;

    ListFixture()
    {
        const DdsFileHeader flat = TestTexture::Header(DxgiFormat::R8G8B8A8Unorm, 4, 4);
        Load(kIcon, TestTexture::Build(flat, 64));
        Load(kAtlas, TestTexture::Build(flat, 64));
    }

    void Load(AssetId id, const std::vector<std::byte>& bytes)
    {
        const AssetBuffer file = AssetImage::ToBuffer(bytes);
        TextureView view;
        REQUIRE(TextureView::Open(file.GetBytes(), view) == AssetReadResult::Success);
        REQUIRE(textures.Load(id, view, context.GetUploader()));
    }

    UiQuad& Add(AssetId texture = {}, UiQuadKind kind = UiQuadKind::Sprite)
    {
        UiQuad& quad = ui.quads.emplace_back();
        quad.rect = {{10.0f, 20.0f}, {30.0f, 40.0f}};
        quad.texture = texture;
        quad.kind = kind;
        return quad;
    }

    std::size_t Build()
    {
        list.Build(ui, textures);
        return list.GetQuads().size();
    }

    // How many are left of a plain sprite with a change.
    template <class Change>
    std::size_t With(Change change)
    {
        ui.Clear();
        change(Add());
        return Build();
    }
};

} // namespace

TEST_CASE("UiDrawList: what the GPU reads")
{
    ListFixture f;
    UiQuad& sprite = f.Add(kIcon);
    sprite.uv = {{0.25f, 0.5f}, {-0.125f, 0.5f}}; // Mirrored.
    sprite.clip = {{1.0f, 2.0f}, {30.0f, 40.0f}};
    sprite.color = {0.1f, 0.2f, 0.3f, 0.4f};
    sprite.rotation = 0.5f;
    sprite.filter = UiFilter::Nearest;
    f.Add();
    f.Add(kAtlas, UiQuadKind::Text).distanceRange = 3.0f;
    REQUIRE(f.Build() == 3);
    const UiQuadData& data = f.list.GetQuads()[0];
    CHECK(data.rect == glm::vec4(10.0f, 20.0f, 30.0f, 40.0f));
    CHECK(data.uv == glm::vec4(0.25f, 0.5f, -0.125f, 0.5f));
    CHECK(data.clip == glm::vec4(1.0f, 2.0f, 31.0f, 42.0f));
    CHECK(data.color == glm::vec4(0.1f, 0.2f, 0.3f, 0.4f));
    CHECK(data.rotation == 0.5f);
    CHECK(data.texture == 101);
    CHECK(data.filter == 1);
    CHECK(f.list.GetQuads()[1].texture == 0);
    CHECK(f.list.GetQuads()[1].filter == 0);
    CHECK(f.list.GetQuads()[2].texture == 102);
    CHECK(f.list.GetQuads()[2].distanceRange == 3.0f);
}

TEST_CASE("UiDrawList: only a change of shader starts a batch, and the order is kept")
{
    ListFixture f;
    CHECK(f.Build() == 0);
    CHECK(f.list.GetBatches().empty());

    // Sprites with everything different: one.
    for (int i = 0; i < 100; ++i)
    {
        UiQuad& quad = f.Add(i % 3 == 0 ? AssetId{} : (i % 3 == 1 ? kIcon : kAtlas));
        quad.rect.position.x = static_cast<float>(i);
        quad.clip = {{0.0f, 0.0f}, {200.0f + static_cast<float>(i), 100.0f}};
        quad.filter = i % 2 == 0 ? UiFilter::Linear : UiFilter::Nearest;
        quad.color.r = static_cast<float>(i);
    }
    REQUIRE(f.Build() == 100);
    REQUIRE(f.list.GetBatches().size() == 1);
    CHECK(f.list.GetBatches()[0].quadCount == 100);
    for (std::size_t i = 0; i < 100; ++i)
    {
        CHECK(f.list.GetQuads()[i].color.r == static_cast<float>(i));
    }

    // A text over them and a sprite over the text: two more. What is left out does not break them.
    TextLayout::Append(f.font.Get(), "AVA\nBW", glm::vec2(0.0f), {}, f.ui);
    f.Add().color.a = 0.0f;
    TextLayout::Append(f.font.Get(), "A", glm::vec2(0.0f), {}, f.ui);
    f.Add();
    REQUIRE(f.Build() == 107);
    REQUIRE(f.list.GetBatches().size() == 3);
    CHECK(f.list.GetBatches()[1].kind == UiQuadKind::Text);
    CHECK(f.list.GetBatches()[1].firstQuad == 100);
    CHECK(f.list.GetBatches()[1].quadCount == 6);
    CHECK(f.list.GetBatches()[2].kind == UiQuadKind::Sprite);
    CHECK(f.list.GetBatches()[2].firstQuad == 106);
    CHECK(f.list.GetBatches()[2].quadCount == 1);
}

TEST_CASE("UiDrawList: what cannot be seen is left out")
{
    ListFixture f;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float infinity = std::numeric_limits<float>::infinity();
    CHECK(f.With([](UiQuad&) {}) == 1);
    for (const float value : {0.0f, -1.0f, nan, infinity})
    {
        CHECK(f.With([&](UiQuad& quad) { quad.rect.size.x = value; }) == 0);
        CHECK(f.With([&](UiQuad& quad) { quad.rect.size.y = value; }) == 0);
        CHECK(f.With([&](UiQuad& quad) { quad.color.a = value; }) == 0);
        CHECK(f.With([&](UiQuad& quad) { quad.clip.size.y = value; }) == 0);
    }
    for (const float value : {nan, infinity, -infinity})
    {
        CHECK(f.With([&](UiQuad& quad) { quad.rect.position.y = value; }) == 0);
        CHECK(f.With([&](UiQuad& quad) { quad.uv.size.x = value; }) == 0);
        CHECK(f.With([&](UiQuad& quad) { quad.color.g = value; }) == 0);
        CHECK(f.With([&](UiQuad& quad) { quad.clip.position.x = value; }) == 0);
        CHECK(f.With([&](UiQuad& quad) { quad.rotation = value; }) == 0);
        CHECK(f.With([&](UiQuad& quad) { quad.distanceRange = value; }) == 0);
    }
}

TEST_CASE("UiDrawList: a clip that touches is empty")
{
    ListFixture f;
    const auto clip = [&](const glm::vec2& position, const glm::vec2& size) {
        return f.With([&](UiQuad& quad) { quad.clip = {position, size}; }) == 1;
    };
    CHECK_FALSE(clip({0.0f, 0.0f}, {10.0f, 100.0f}));
    CHECK(clip({0.0f, 0.0f}, {10.5f, 100.0f}));
    CHECK_FALSE(clip({40.0f, 0.0f}, {10.0f, 100.0f}));
    CHECK(clip({39.5f, 0.0f}, {10.0f, 100.0f}));
    CHECK_FALSE(clip({0.0f, 0.0f}, {100.0f, 20.0f}));
    CHECK_FALSE(clip({0.0f, 60.0f}, {100.0f, 20.0f}));
    CHECK(clip({20.0f, 30.0f}, {1.0f, 1.0f})); // Inside of the quad.
    // Turned by 90 degrees it goes from 5 to 45 and from 25 to 55.
    const auto turned = [&](const glm::vec2& position, const glm::vec2& size) {
        return f.With([&](UiQuad& quad) {
            quad.clip = {position, size};
            quad.rotation = 1.5707964f;
        }) == 1;
    };
    CHECK(turned({0.0f, 0.0f}, {6.0f, 100.0f}));
    CHECK_FALSE(turned({0.0f, 0.0f}, {4.0f, 100.0f}));
    CHECK_FALSE(turned({0.0f, 0.0f}, {100.0f, 24.0f}));
    CHECK(turned({0.0f, 0.0f}, {100.0f, 26.0f}));
}

TEST_CASE("UiDrawList: textures that are missing, or not 2D")
{
    ListFixture f;
    DdsFileHeader volume = TestTexture::Header(DxgiFormat::R8G8B8A8Unorm, 4, 4);
    volume.m_header.m_depth = 2;
    volume.m_headerDxt10.m_resourceDimension = DdsHeaderDxt10::kDimensionTexture3D;
    f.Load(kVolume, TestTexture::Build(volume, 128));
    f.Add(kMissing);
    f.Add(kVolume);
    f.Add(kMissing, UiQuadKind::Text);
    f.Add(kVolume, UiQuadKind::Text);
    f.Add(AssetId{}, UiQuadKind::Text);
    CHECK(f.Build() == 0);
    f.Add(kIcon);
    f.Add(kMissing);
    f.Add(kIcon);
    f.Add();
    CHECK(f.Build() == 3);
    f.textures.Release(kIcon);
    CHECK(f.Build() == 1);
}

TEST_CASE("UiDrawList: building again allocates nothing")
{
    ListFixture f;
    for (int i = 0; i < 300; ++i)
    {
        f.Add(i % 2 == 0 ? kIcon : AssetId{});
        TextLayout::Append(f.font.Get(), "AVAVA", glm::vec2(0.0f), {}, f.ui);
    }
    REQUIRE(f.Build() == 1800);
    CHECK(f.list.GetBatches().size() == 600);
    const std::size_t before = AllocationCounter::GetCount();
    for (int frame = 0; frame < 20; ++frame)
    {
        f.Build();
    }
    CHECK(AllocationCounter::GetCount() == before);
}
