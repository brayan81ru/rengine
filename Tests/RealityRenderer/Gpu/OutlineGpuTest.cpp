// The outline of the selection over the image of a SceneRenderer. The scenes are black and the format is not sRGB, so
// a white outline leaves in each pixel its opacity.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "RendererFixture.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <string_view>

using namespace reality;
using core::AssetId;
using renderer::SceneDebugView;

namespace
{

constexpr std::uint32_t kSize = 256;
constexpr Image::Pixel kBlack{0, 0, 0, 255};

struct OutlineFixture : RendererFixture
{
    explicit OutlineFixture(rhi::Device& usedDevice, std::uint32_t outputSize = kSize, std::uint32_t imageSize = kSize)
        : RendererFixture(usedDevice, nvrhi::Format::RGBA8_UNORM, outputSize, imageSize)
        , quad(AddMesh("Quad", MeshSource::Quad()))
        , black(AddMaterial("Black", MaterialBuilder().Parameter("BaseColorFactor", {0.0f, 0.0f, 0.0f, 1.0f})))
    {
    }

    // The pixels [left, right) x [top, bottom) of an image of kSize, at a distance.
    renderer::MeshProxy& AddRectangle(int left, int top, int right, int bottom, double distance, AssetId material)
    {
        const double pixel = 2.0 * distance / kSize;
        renderer::MeshProxy& proxy = AddInstance(quad, material,
                                                 {((left + right) * 0.5 - kSize * 0.5) * pixel,
                                                  (kSize * 0.5 - (top + bottom) * 0.5) * pixel, -distance});
        proxy.world.m_scale = {(right - left) * 0.5 * pixel, (bottom - top) * 0.5 * pixel, 1.0};
        return proxy;
    }

    Image Draw() { return Render(SceneDebugView::None); }

    std::uint32_t CountPasses() const
    {
        const auto passes = graph.GetPasses();
        return static_cast<std::uint32_t>(std::count_if(passes.begin(), passes.end(), [](const auto& pass) {
            return std::string_view(pass.name).starts_with("Outline");
        }));
    }

    AssetId quad;
    AssetId black;
    ScopedCVar color{"r.Outline.Color", std::string("#FFFFFFFF")};
};

// Of a pixel whose nearest one of the silhouette is at a distance.
double GetOpacity(double distance, double thickness)
{
    return std::clamp((thickness + 0.5 - distance) * 2.0, 0.0, 1.0);
}

} // namespace

TEST_CASE("Outline: the exact thickness at any distance, with nothing painted inside")
{
    RunValidated([](rhi::Device& device) {
        OutlineFixture f(device);
        const int left = 100;
        const int top = 90;
        const int right = 150;
        const int bottom = 170;
        f.AddRectangle(left, top, right, bottom, 1.0, f.black).isSelected = true;
        for (const float thickness : {1.0f, 2.5f, 3.0f, 17.0f, 64.0f})
        {
            const ScopedCVar cvar("r.Outline.Thickness", thickness);
            for (const double distance : {0.6, 5.0, 1.0e4})
            {
                CAPTURE(thickness);
                CAPTURE(distance);
                f.scene.meshes.clear();
                f.scene.materials.clear();
                f.AddRectangle(left, top, right, bottom, distance, f.black).isSelected = true;
                const Image image = f.Draw();
                std::uint32_t wrong = 0;
                for (int y = 0; y < static_cast<int>(kSize); ++y)
                {
                    for (int x = 0; x < static_cast<int>(kSize); ++x)
                    {
                        const double dx = x - std::clamp(x, left, right - 1);
                        const double dy = y - std::clamp(y, top, bottom - 1);
                        const double length = std::sqrt(dx * dx + dy * dy);
                        const double expected = length == 0.0 ? 0.0 : GetOpacity(length, double{thickness});
                        const int code = image.At(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y))[0];
                        wrong += std::abs(code - expected * 255.0) > 1.0 ? 1u : 0u;
                    }
                }
                CHECK(wrong == 0);
            }
        }
        {
            // Half of a pixel: one, with half of the opacity.
            const ScopedCVar cvar("r.Outline.Thickness", 0.5f);
            const Image image = f.Draw();
            CHECK(Image::IsClose(image.At(99, 128), {128, 128, 128, 255}));
            CHECK(Image::IsClose(image.At(98, 128), kBlack));
        }
    });
}

TEST_CASE("Outline: around any silhouette, as the exact distance")
{
    RunValidated([](rhi::Device& device) {
        constexpr std::uint32_t kImage = 128;
        OutlineFixture f(device, kImage, kImage);
        const AssetId sphere = f.AddMesh("Sphere", MeshSource::Sphere(24));
        const AssetId waves = f.AddMesh("Waves", MeshSource::Waves(40));
        const AssetId twoSided = f.AddMaterial(
            "TwoSided", MaterialBuilder().TwoSided().Parameter("BaseColorFactor", {0.0f, 0.0f, 0.0f, 1.0f}));
        for (int i = 0; i < 7; ++i)
        {
            renderer::MeshProxy& proxy =
                f.AddInstance(sphere, f.black, {std::sin(i * 2.3) * 2.0, std::cos(i * 1.7) * 2.0, -3.0});
            proxy.world.m_scale = glm::dvec3(0.1 + 0.07 * i);
            proxy.isSelected = true;
        }
        renderer::MeshProxy& mirrored = f.AddInstance(waves, twoSided, {0.3, 0.2, -2.5});
        mirrored.world.m_scale = {-0.4, 0.3, 0.6};
        mirrored.world.m_rotation = glm::dquat::wxyz(std::cos(0.6), 0.0, std::sin(0.6), 0.0);
        mirrored.isSelected = true;

        // Also over the debug views.
        const Image outlined = f.Render(SceneDebugView::Depth);
        const ScopedCVar silent("r.Outline.Thickness", 0.0f);
        const Image silhouette = f.Render(SceneDebugView::Depth);
        std::vector<glm::ivec2> seeds;
        for (std::uint32_t y = 0; y < kImage; ++y)
        {
            for (std::uint32_t x = 0; x < kImage; ++x)
            {
                if (silhouette.At(x, y)[0] != 0)
                {
                    seeds.emplace_back(static_cast<int>(x), static_cast<int>(y));
                }
            }
        }
        CHECK(seeds.size() > 500);
        CHECK(outlined.bytes != silhouette.bytes);

        for (const float thickness : {3.0f, 12.0f})
        {
            CAPTURE(thickness);
            const ScopedCVar cvar("r.Outline.Thickness", thickness);
            const Image image = f.Draw();
            std::uint32_t wrong = 0;
            for (int y = 0; y < static_cast<int>(kImage); ++y)
            {
                for (int x = 0; x < static_cast<int>(kImage); ++x)
                {
                    int squared = std::numeric_limits<int>::max();
                    for (const glm::ivec2& seed : seeds)
                    {
                        const int dx = seed.x - x;
                        const int dy = seed.y - y;
                        squared = std::min(squared, dx * dx + dy * dy);
                    }
                    if (squared == 0)
                    {
                        continue; // Inside: the lines between the objects.
                    }
                    const double expected = GetOpacity(std::sqrt(squared), double{thickness});
                    const int code = image.At(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y))[0];
                    wrong += std::abs(code - expected * 255.0) > 1.0 ? 1u : 0u;
                }
            }
            CHECK(wrong == 0);
        }
    });
}

TEST_CASE("Outline: an object that is partly hidden has both colors at once")
{
    RunValidated([](rhi::Device& device) {
        OutlineFixture f(device);
        const ScopedCVar visible("r.Outline.Color", std::string("#FFA000"));
        const ScopedCVar occluded("r.Outline.OccludedColor", std::string("#00FF0080"));
        f.AddRectangle(80, 80, 176, 176, 7.0, f.black).isSelected = true;
        f.AddRectangle(128, 0, 256, 256, 3.0, f.black); // In front of its right half.
        f.AddRectangle(0, 0, 256, 256, 20.0, f.black); // Behind.
        const Image::Pixel front{255, 160, 0, 255};
        const Image::Pixel hidden{0, 128, 0, 255};
        for (int frame = 0; frame < 3; ++frame)
        {
            const Image image = f.Draw();
            for (std::uint32_t i = 1; i <= 3; ++i)
            {
                CAPTURE(i);
                CHECK(Image::IsClose(image.At(80 - i, 128), front));
                CHECK(Image::IsClose(image.At(175 + i, 128), hidden));
                for (std::uint32_t x = 80; x < 176; ++x)
                {
                    CHECK(Image::IsClose(image.At(x, 80 - i), x < 128 ? front : hidden));
                    CHECK(Image::IsClose(image.At(x, 175 + i), x < 128 ? front : hidden));
                }
            }
            CHECK(Image::IsClose(image.At(76, 128), kBlack));
            CHECK(Image::IsClose(image.At(179, 128), kBlack));
            CHECK(Image::IsClose(image.At(100, 100), kBlack));
            CHECK(Image::IsClose(image.At(150, 100), kBlack));
        }
        // All of it.
        f.scene.meshes[1].world.m_scale = glm::dvec3(10.0);
        const Image image = f.Draw();
        CHECK(Image::IsClose(image.At(79, 128), hidden));
        CHECK(Image::IsClose(image.At(176, 128), hidden));
    });
}

TEST_CASE("Outline: the holes of a masked material have theirs")
{
    RunValidated([](rhi::Device& device) {
        OutlineFixture f(device);
        std::vector<std::array<std::uint8_t, 4>> texels(16, {0, 0, 0, 255});
        for (const std::size_t hole : {5u, 6u, 9u, 10u})
        {
            texels[hole][3] = 0;
        }
        const AssetId masked =
            f.AddMaterial("Masked", MaterialBuilder()
                                        .Blend(core::MaterialBlendMode::Masked)
                                        .Texture("BaseColorTexture", f.AddTexture("Holes", 4, 4, texels)));
        // The hole is from 96 to 160.
        f.AddRectangle(64, 64, 192, 192, 2.0, masked).isSelected = true;
        const Image image = f.Draw();
        const auto isPainted = [&](std::uint32_t x) { return image.At(x, 128)[0] == 255; };
        for (std::uint32_t x = 0; x < kSize; ++x)
        {
            CAPTURE(x);
            const bool isExpected =
                (x >= 61 && x < 64) || (x >= 96 && x < 99) || (x >= 157 && x < 160) || (x >= 192 && x < 195);
            CHECK(isPainted(x) == isExpected);
        }
    });
}

TEST_CASE("Outline: each object has its line, of its color, also over another selected one")
{
    RunValidated([](rhi::Device& device) {
        OutlineFixture f(device);
        const ScopedCVar occluded("r.Outline.OccludedColor", std::string("#FF0000"));
        f.AddRectangle(60, 60, 120, 120, 2.0, f.black).isSelected = true;
        f.AddRectangle(100, 80, 160, 100, 4.0, f.black).isSelected = true; // Behind the first one.
        f.AddRectangle(200, 60, 220, 120, 3.0, f.black).isSelected = true; // Apart.
        f.AddRectangle(60, 200, 120, 220, 3.0, f.black); // Not selected.
        const Image image = f.Draw();
        std::uint32_t red = 0;
        for (std::uint32_t y = 0; y < kSize; ++y)
        {
            for (std::uint32_t x = 0; x < kSize; ++x)
            {
                const Image::Pixel pixel = image.At(x, y);
                red += pixel[0] != pixel[1] ? 1u : 0u;
            }
        }
        CHECK(red == 0);
        std::string row;
        for (std::uint32_t x = 0; x < kSize; ++x)
        {
            row += image.At(x, 90)[0] == 255 ? '#' : '.';
        }
        const std::string line(3, '#');
        // From 120 the line of the first one, over the one behind it.
        CHECK(row == std::string(57, '.') + line + std::string(60, '.') + line + std::string(37, '.') + line
                  + std::string(34, '.') + line + std::string(20, '.') + line + std::string(33, '.'));
        for (std::uint32_t y = 190; y < 230; ++y)
        {
            CHECK(image.At(90, y)[0] == 0);
        }
        f.scene.meshes[2].outlineColor = 0xFF00FF00u; // The one apart: green, opaque.
        const Image colored = f.Draw();
        CHECK(colored.At(198, 90) == Image::Pixel{0, 255, 0, 255});
        CHECK(colored.At(58, 90) == Image::Pixel{255, 255, 255, 255});
    });
}

TEST_CASE("Outline: nothing is declared without a selection or without thickness")
{
    RunValidated([](rhi::Device& device) {
        OutlineFixture f(device);
        renderer::MeshProxy& proxy = f.AddRectangle(100, 100, 150, 150, 1.0, f.black);
        CHECK(f.Draw().CountDifferent(kBlack) == 0);
        CHECK(f.CountPasses() == 0);
        proxy.isSelected = true;
        CHECK(f.Draw().CountDifferent(kBlack) > 0);
        CHECK(f.CountPasses() == 4 + 4); // The last ones, of 4, 2, 1 and 1 pixels.
        {
            const ScopedCVar thickness("r.Outline.Thickness", 0.0f);
            CHECK(f.Draw().CountDifferent(kBlack) == 0);
            CHECK(f.CountPasses() == 0);
        }
        // Out of the view.
        proxy.world.m_position.z = 5.0;
        CHECK(f.Draw().CountDifferent(kBlack) == 0);
        CHECK(f.CountPasses() == 0);
    });
}

TEST_CASE("Outline: it is scaled with the image when the output has another size")
{
    RunValidated([](rhi::Device& device) {
        OutlineFixture f(device, kSize, kSize / 2);
        f.AddRectangle(100, 100, 150, 150, 1.0, f.black).isSelected = true;
        const Image image = f.Draw();
        double left = 0.0;
        for (std::uint32_t x = 0; x < 100; ++x)
        {
            left += image.At(x, 128)[0] / 255.0;
        }
        CAPTURE(left);
        CHECK(std::abs(left - 6.0) < 1.1);
        CHECK(image.At(99, 128)[0] == 255);
        CHECK(image.At(100, 128)[0] == 0);
        CHECK(image.At(150, 128)[0] == 255);
    });
}
