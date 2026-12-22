// Sprites and text over the image of a SceneRenderer. The scenes are black and, unless it is said, the format is not
// sRGB, so something white leaves in each pixel its opacity.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "../UiFont.h"
#include "RendererFixture.h"

#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderer/UI/TextLayout.h>
#include <RealityRenderer/UI/UiProxy.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <span>
#include <string>
#include <string_view>

using namespace reality;
using core::AssetId;
using renderer::SceneDebugView;
using renderer::TextLayout;
using renderer::TextStyle;
using renderer::UiFilter;
using renderer::UiQuad;
using renderer::UiRect;

namespace
{

constexpr std::uint32_t kSize = 256;
constexpr Image::Pixel kBlack{0, 0, 0, 255};
constexpr Image::Pixel kWhite{255, 255, 255, 255};

struct UiFixture : RendererFixture
{
    explicit UiFixture(rhi::Device& usedDevice, nvrhi::Format format = nvrhi::Format::RGBA8_UNORM)
        : RendererFixture(usedDevice, format, kSize, kSize)
    {
    }

    UiQuad& Add(const UiRect& rect, const glm::vec4& color = glm::vec4(1.0f), AssetId texture = {})
    {
        return scene.ui.quads.emplace_back(UiQuad{.rect = rect, .color = color, .texture = texture});
    }

    Image Draw() { return Render(SceneDebugView::None); }

    std::uint32_t CountPasses(std::string_view name) const
    {
        const auto passes = graph.GetPasses();
        return static_cast<std::uint32_t>(
            std::count_if(passes.begin(), passes.end(), [&](const auto& pass) { return pass.name == name; }));
    }
};

} // namespace

TEST_CASE("UI: the edges and the corners of the text are sharp from 8 to 200 pixels")
{
    RunValidated([](rhi::Device& device) {
        UiFixture f(device);
        const UiFont font(f.AddTexture("Atlas", UiFont::kAtlasSize, UiFont::kAtlasSize, UiFont::MakeAtlas()));
        for (const float size : {8.0f, 9.7f, 12.0f, 16.0f, 24.0f, 33.3f, 48.0f, 96.0f, 200.0f})
        {
            CAPTURE(size);
            const glm::vec2 position(20.3f, 10.6f); // Not in the grid of the pixels.
            f.scene.ui.Clear();
            TextStyle style;
            style.size = size;
            TextLayout::Append(font.Get(), "A", position, style, f.scene.ui);
            const Image image = f.Draw();
            const double left = position.x;
            const double right = left + UiFont::kWidth * size;
            const double bottom = std::floor(position.y + UiFont::kAscender * size + 0.5f);
            const double top = bottom - UiFont::kHeight * size;
            double largest = 0.0;
            for (std::uint32_t y = 0; y < kSize; ++y)
            {
                for (std::uint32_t x = 0; x < kSize; ++x)
                {
                    // Of the center of the pixel to the nearest side.
                    const double distance = std::min({x + 0.5 - left, right - x - 0.5, y + 0.5 - top, bottom - y - 0.5});
                    const double expected = std::clamp(distance + 0.5, 0.0, 1.0) * 255.0;
                    largest = std::max(largest, std::abs(image.At(x, y)[0] - expected));
                }
            }
            // Of 255. Not zero because of the 8 bits of the atlas, and of those with which the GPU places its texels.
            CAPTURE(largest);
            CHECK(largest <= 8.0);
        }
    });
}

TEST_CASE("UI: the lines and the kerning of a text are where they were measured")
{
    RunValidated([](rhi::Device& device) {
        UiFixture f(device);
        const UiFont font(f.AddTexture("Atlas", UiFont::kAtlasSize, UiFont::kAtlasSize, UiFont::MakeAtlas()));
        TextStyle style;
        style.size = 32.0f; // Boxes of 16 x 24.
        style.maxWidth = 80.0f;
        TextLayout::Append(font.Get(), "WAV WW\nA", {8.0f, 8.0f}, style, f.scene.ui);
        const Image image = f.Draw();
        const auto getRow = [&](std::uint32_t y) {
            std::string row;
            for (std::uint32_t x = 0; x < 80; x += 2)
            {
                row += image.At(x, y)[0] >= 248 ? '#' : (image.At(x, y)[0] <= 7 ? '.' : '?');
            }
            return row;
        };
        const std::string box(8, '#');
        // Pens at 8, 40 and 40 + 20 - 4 = 56: A touches V.
        CHECK(getRow(30) == "...." + box + std::string(8, '.') + box + box + std::string(4, '.'));
        CHECK(getRow(70) == "...." + box + std::string(8, '.') + box + std::string(12, '.'));
        CHECK(getRow(110) == "...." + box + std::string(28, '.'));
        CHECK(getRow(44) == std::string(40, '.'));
        CHECK(getRow(84) == std::string(40, '.'));
    });
}

TEST_CASE("UI: color, opacity and order, with the blend of each kind of format")
{
    RunValidated([](rhi::Device& device) {
        const std::array<std::array<std::uint8_t, 4>, 1> half{{{255, 255, 255, 128}}};
        for (const bool isSrgb : {false, true})
        {
            CAPTURE(isSrgb);
            UiFixture f(device, isSrgb ? nvrhi::Format::SRGBA8_UNORM : nvrhi::Format::RGBA8_UNORM);
            const AssetId texture = f.AddTexture("Half", 1, 1, half);
            const UiFont font(f.AddTexture("Atlas", UiFont::kAtlasSize, UiFont::kAtlasSize, UiFont::MakeAtlas()));
            f.Add({{0.0f, 0.0f}, {64.0f, 256.0f}}, {0.5f, 0.0f, 1.0f, 1.0f});
            f.Add({{64.0f, 0.0f}, {64.0f, 256.0f}}, {1.0f, 0.0f, 0.5f, 0.5f});
            f.Add({{128.0f, 0.0f}, {64.0f, 256.0f}});
            f.Add({{0.0f, 128.0f}, {256.0f, 64.0f}}, {1.0f, 0.0f, 0.0f, 0.5f}, texture);
            TextStyle style;
            style.size = 100.0f;
            style.color = {0.0f, 1.0f, 0.0f, 0.5f};
            TextLayout::Append(font.Get(), "A", {130.0f, -30.0f}, style, f.scene.ui); // Until y = 70.
            const Image image = f.Draw();
            CHECK(Image::IsClose(image.At(32, 64), {188, 0, 255, 255})); // 0.5 linear is the code 188.
            // Of 1 and 0.5, a half: in linear space, or of their codes.
            CHECK(Image::IsClose(image.At(96, 64),
                                 isSrgb ? Image::Pixel{188, 0, 137, 255} : Image::Pixel{128, 0, 94, 255}));
            CHECK(Image::IsClose(image.At(160, 100), kWhite));
            CHECK(Image::IsClose(image.At(160, 30),
                                 isSrgb ? Image::Pixel{188, 255, 188, 255} : Image::Pixel{128, 255, 128, 255}));
            // Red with an opacity of 128 / 255 / 2 over white and over black.
            CHECK(Image::IsClose(image.At(160, 160),
                                 isSrgb ? Image::Pixel{255, 225, 225, 255} : Image::Pixel{255, 191, 191, 255}));
            CHECK(Image::IsClose(image.At(224, 160), isSrgb ? Image::Pixel{137, 0, 0, 255} : Image::Pixel{64, 0, 0, 255}));
            CHECK(Image::IsClose(image.At(224, 64), kBlack));

            // A sprite over a text, and over the debug views too.
            f.Add({{130.0f, 0.0f}, {60.0f, 40.0f}}, {0.0f, 0.0f, 1.0f, 1.0f});
            CHECK(Image::IsClose(f.Render(SceneDebugView::Normal).At(160, 30), {0, 0, 255, 255}));
        }
    });
}

TEST_CASE("UI: filters, parts of a texture and rotation")
{
    RunValidated([](rhi::Device& device) {
        UiFixture f(device);
        std::vector<std::array<std::uint8_t, 4>> texels;
        for (int i = 0; i < 16; ++i)
        {
            texels.push_back({static_cast<std::uint8_t>(i * 16), static_cast<std::uint8_t>(255 - i * 16), 0, 255});
        }
        const AssetId texture = f.AddTexture("Texels", 4, 4, texels);
        // LinearToSrgb of what is in the texture.
        const auto encode = [](double code) {
            const double value = code / 255.0;
            const double encoded = value <= 0.0031308 ? value * 12.92 : 1.055 * std::pow(value, 1.0 / 2.4) - 0.055;
            return static_cast<int>(std::lround(encoded * 255.0));
        };
        const auto getTexel = [&](std::uint32_t x, std::uint32_t y) {
            const auto& texel = texels[y * 4 + x];
            return Image::Pixel{encode(texel[0]), encode(texel[1]), 0, 255};
        };

        // A texel for each pixel is exact with both filters, and the texture does not repeat.
        for (const UiFilter filter : {UiFilter::Linear, UiFilter::Nearest})
        {
            f.scene.ui.Clear();
            f.Add({{100.0f, 50.0f}, {4.0f, 4.0f}}, glm::vec4(1.0f), texture).filter = filter;
            const Image image = f.Draw();
            for (std::uint32_t y = 0; y < 4; ++y)
            {
                for (std::uint32_t x = 0; x < 4; ++x)
                {
                    CHECK(Image::IsClose(image.At(100 + x, 50 + y), getTexel(x, y)));
                }
            }
            CHECK(image.CountDifferent(kBlack) == 16);
        }

        f.scene.ui.Clear();
        f.Add({{0.0f, 0.0f}, {64.0f, 64.0f}}, glm::vec4(1.0f), texture).filter = UiFilter::Nearest;
        f.Add({{64.0f, 0.0f}, {64.0f, 64.0f}}, glm::vec4(1.0f), texture);
        UiQuad& part = f.Add({{0.0f, 64.0f}, {64.0f, 64.0f}}, glm::vec4(1.0f), texture);
        part.uv = {{0.5f, 0.25f}, {0.25f, 0.25f}};
        part.filter = UiFilter::Nearest;
        // Clockwise: the left column goes to the top.
        UiQuad& turned = f.Add({{128.0f, 144.0f}, {64.0f, 32.0f}}, glm::vec4(1.0f), texture);
        turned.rotation = 1.5707964f;
        turned.filter = UiFilter::Nearest;
        const Image image = f.Draw();
        for (std::uint32_t y = 0; y < 64; ++y)
        {
            for (std::uint32_t x = 0; x < 64; ++x)
            {
                CHECK(Image::IsClose(image.At(x, y), getTexel(x / 16, y / 16)));
                CHECK(Image::IsClose(image.At(x, 64 + y), getTexel(2, 1)));
            }
        }
        // In the middle of the centers of four texels.
        CHECK(std::abs(image.At(80, 16)[0] - encode(40.0)) <= 3);
        CHECK(Image::IsClose(image.At(64, 0), getTexel(0, 0))); // Clamped.
        // From 144 to 176 and from 128 to 192.
        CHECK(Image::IsClose(image.At(172, 134), getTexel(0, 0)));
        CHECK(Image::IsClose(image.At(148, 134), getTexel(0, 3)));
        CHECK(Image::IsClose(image.At(172, 186), getTexel(3, 0)));
        CHECK(Image::IsClose(image.At(148, 186), getTexel(3, 3)));
        CHECK(Image::IsClose(image.At(140, 160), kBlack));
        CHECK(Image::IsClose(image.At(180, 160), kBlack));
    });
}

TEST_CASE("UI: nothing is drawn out of the clip, which is exact")
{
    RunValidated([](rhi::Device& device) {
        UiFixture f(device);
        const UiFont font(f.AddTexture("Atlas", UiFont::kAtlasSize, UiFont::kAtlasSize, UiFont::MakeAtlas()));
        // Pixels whose center is inside: from 10 to 29, and from 21 to 40.
        const UiRect clip{{10.0f, 20.6f}, {20.0f, 20.0f}};
        TextStyle style;
        style.size = 200.0f;
        style.clip = clip;
        const auto check = [&] {
            const Image image = f.Draw();
            for (std::uint32_t y = 0; y < kSize; ++y)
            {
                for (std::uint32_t x = 0; x < kSize; ++x)
                {
                    const bool isInside = x >= 10 && x < 30 && y >= 21 && y < 41;
                    if (!Image::IsClose(image.At(x, y), isInside ? kWhite : kBlack))
                    {
                        CAPTURE(x);
                        CAPTURE(y);
                        FAIL("Wrong pixel");
                    }
                }
            }
        };
        f.Add({{-200.0f, -200.0f}, {600.0f, 600.0f}}).clip = clip;
        check();
        f.scene.ui.quads[0].rotation = 0.7f; // The clip does not turn.
        check();
        f.scene.ui.Clear();
        TextLayout::Append(font.Get(), "A", {0.0f, -60.0f}, style, f.scene.ui);
        check();
    });
}

TEST_CASE("UI: without a camera, and nothing is declared if there is nothing to draw")
{
    RunValidated([](rhi::Device& device) {
        UiFixture f(device);
        f.Draw();
        CHECK(f.CountPasses("UI") == 0);
        CHECK(f.CountPasses("UploadDynamicBuffer") == 0);
        f.Add({{0.0f, 0.0f}, {9.0f, 9.0f}}, glm::vec4(1.0f), AssetId::FromPath("Missing.dds"));
        CHECK(f.Draw().CountDifferent(kBlack) == 0);
        CHECK(f.CountPasses("UI") == 0);

        f.scene.camera.reset();
        f.Add({{16.0f, 16.0f}, {8.0f, 8.0f}});
        for (const bool isSceneAsked : {true, false})
        {
            CAPTURE(isSceneAsked);
            std::vector<std::vector<std::byte>> readbacks;
            f.RunFrame({},
                       [&](rendercore::RenderGraph& graph) {
                           const rendercore::RdgTextureId output = graph.ImportTexture("Output", *f.target);
                           if (isSceneAsked)
                           {
                               CHECK_FALSE(f.sceneRenderer->AddPasses(graph, f.scene, output));
                           }
                           rendercore::RdgPassBuilder clear =
                               graph.AddPass("Clear", rendercore::RdgPassKind::Raster);
                           clear.Color({.texture = output,
                                        .load = rendercore::RdgLoad::Clear,
                                        .clearColor = nvrhi::Color(0.0f, 0.0f, 0.0f, 1.0f)});
                           clear.Execute([](const rendercore::RdgPassContext&) {});
                           f.sceneRenderer->AddUiPass(graph, f.scene.ui, output);
                       },
                       std::span(std::addressof(f.target), 1), readbacks);
            const Image image{kSize, kSize, readbacks[0]};
            CHECK(image.CountDifferent(kBlack) == 64);
            CHECK(Image::IsClose(image.At(16, 16), kWhite));
            CHECK(Image::IsClose(image.At(23, 23), kWhite));
            CHECK(f.CountPasses("UI") == 1);
        }
    });
}

TEST_CASE("UI: there is room for many quads and batches")
{
    RunValidated([](rhi::Device& device) {
        UiFixture f(device);
        const UiFont font(f.AddTexture("Atlas", UiFont::kAtlasSize, UiFont::kAtlasSize, UiFont::MakeAtlas()));
        TextStyle style;
        style.size = 16.0f;
        // More than the initial capacity several times, while it is being used. Only the last ones are seen.
        for (const int count : {1, 700, 5000, 40000, 3})
        {
            CAPTURE(count);
            f.scene.ui.Clear();
            for (int i = 0; i < count; ++i)
            {
                f.Add({{300.0f, 0.0f}, {1.0f, 1.0f}});
                if (i % 50 == 0)
                {
                    TextLayout::Append(font.Get(), "A", {300.0f, 0.0f}, style, f.scene.ui);
                }
            }
            f.Add({{32.0f, 32.0f}, {8.0f, 8.0f}});
            TextLayout::Append(font.Get(), "A", {64.0f, 32.0f}, style, f.scene.ui); // 8 x 12, from y = 36.
            const Image image = f.Draw();
            std::uint32_t covered = 0;
            for (std::uint32_t y = 0; y < kSize; ++y)
            {
                for (std::uint32_t x = 0; x < kSize; ++x)
                {
                    covered += image.At(x, y)[0] >= 248 ? 1u : 0u;
                }
            }
            CHECK(covered == 64 + 96);
            CHECK(Image::IsClose(image.At(35, 35), kWhite));
            CHECK(Image::IsClose(image.At(68, 40), kWhite));
        }
    });
}
