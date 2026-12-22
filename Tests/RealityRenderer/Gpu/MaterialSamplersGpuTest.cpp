// Every address mode and filter of the materials, although they share samplers: renderer::MaterialSamplers.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "RendererFixture.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <span>
#include <string>
#include <vector>

using namespace reality;
using core::AssetId;
using core::MaterialAddressMode;
using core::MaterialFilter;
using renderer::SceneDebugView;

namespace
{

constexpr std::array kModes{MaterialAddressMode::Repeat, MaterialAddressMode::MirroredRepeat,
                            MaterialAddressMode::ClampToEdge};

// The rule of Vulkan for the texel of an integer coordinate (Texel Input Validation, wrapping operation).
int Wrap(int texel, int size, MaterialAddressMode mode)
{
    const auto modulo = [](int value, int divisor) { return (value % divisor + divisor) % divisor; };
    switch (mode)
    {
    case MaterialAddressMode::Repeat:
        return modulo(texel, size);
    case MaterialAddressMode::MirroredRepeat:
    {
        const int position = modulo(texel, 2 * size) - size;
        return size - 1 - (position >= 0 ? position : -(1 + position));
    }
    case MaterialAddressMode::ClampToEdge:
        break;
    }
    return std::clamp(texel, 0, size - 1);
}

// A quad that fills the image, whose coordinates go from first to first + extent, downwards.
MeshSource MakeQuad(float first, float extent)
{
    MeshSource quad = MeshSource::Quad();
    for (MeshSource::Vertex& vertex : quad.vertices)
    {
        vertex.texCoord = vertex.texCoord * extent + first;
    }
    return quad;
}

} // namespace

TEST_CASE("Material samplers: with each address mode, the nearest texel is the one that Vulkan gives")
{
    RunValidated([](rhi::Device& device) {
        RendererFixture f(device, nvrhi::Format::RGBA8_UNORM);
        constexpr int kTexels = 4;
        std::vector<std::array<std::uint8_t, 4>> texels;
        for (int y = 0; y < kTexels; ++y)
        {
            for (int x = 0; x < kTexels; ++x)
            {
                texels.push_back(
                    {static_cast<std::uint8_t>(40 + x * 60), static_cast<std::uint8_t>(40 + y * 60), 0, 255});
            }
        }
        const AssetId texture = f.AddTexture("Texture", kTexels, kTexels, texels);
        constexpr float kFirst = -2.5f;
        constexpr float kExtent = 5.0f;
        const AssetId quad = f.AddMesh("Quad", MakeQuad(kFirst, kExtent));
        f.AddInstance(quad, AssetId{}, {0.0, 0.0, -1.0});
        for (const MaterialAddressMode u : kModes)
        {
            for (const MaterialAddressMode v : kModes)
            {
                CAPTURE(static_cast<int>(u));
                CAPTURE(static_cast<int>(v));
                f.scene.materials[0] = f.AddMaterial(
                    "Nearest" + std::to_string(static_cast<int>(u) * 3 + static_cast<int>(v)),
                    MaterialBuilder().Texture("BaseColorTexture", texture, MaterialFilter::Nearest).Address(u, v));
                const Image image = f.Render(SceneDebugView::BaseColor);
                std::uint32_t wrong = 0;
                for (std::uint32_t y = 0; y < image.height; ++y)
                {
                    for (std::uint32_t x = 0; x < image.width; ++x)
                    {
                        const auto toTexel = [&](std::uint32_t pixel) {
                            const float coordinate =
                                kFirst + kExtent * (static_cast<float>(pixel) + 0.5f) / static_cast<float>(image.width);
                            return static_cast<int>(std::floor(coordinate * static_cast<float>(kTexels)));
                        };
                        const auto& texel = texels[static_cast<std::size_t>(Wrap(toTexel(y), kTexels, v) * kTexels
                                                                            + Wrap(toTexel(x), kTexels, u))];
                        const Image::Pixel pixel = image.At(x, y);
                        // Linear in the texture and in sRGB in the output: only which texel it is matters.
                        const auto isTexel = [&](int code, std::uint8_t value) {
                            const double linear = value / 255.0;
                            const double encoded =
                                linear <= 0.0031308 ? linear * 12.92 : 1.055 * std::pow(linear, 1.0 / 2.4) - 0.055;
                            return std::abs(code - encoded * 255.0) < 3.0;
                        };
                        wrong += isTexel(pixel[0], texel[0]) && isTexel(pixel[1], texel[1]) ? 0u : 1u;
                    }
                }
                CHECK(wrong == 0);
            }
        }
    });
}

TEST_CASE("Material samplers: the nearest filter has no seam of another level where a texture repeats or folds")
{
    RunValidated([](rhi::Device& device) {
        RendererFixture f(device, nvrhi::Format::RGBA8_UNORM);
        // Each level has its own color. Level 0 is what a texture as large as its repetition on the screen uses.
        constexpr std::array<std::uint32_t, 5> kSizes{16, 8, 4, 2, 1};
        std::vector<std::array<std::uint8_t, 4>> texels;
        for (std::size_t level = 0; level < kSizes.size(); ++level)
        {
            const std::array<std::uint8_t, 4> color{static_cast<std::uint8_t>(level == 0 ? 255 : 0),
                                                    static_cast<std::uint8_t>(level == 0 ? 0 : 255), 0, 255};
            texels.insert(texels.end(), std::size_t{kSizes[level]} * kSizes[level], color);
        }
        const std::span<const std::array<std::uint8_t, 4>> all(texels);
        std::vector<std::byte> file = TestTexture::Build(
            TestTexture::Header(core::DxgiFormat::R8G8B8A8Unorm, kSizes[0], kSizes[0],
                                 static_cast<std::uint32_t>(kSizes.size())), all.size_bytes());
        std::memcpy(file.data() + sizeof(core::DdsFileHeader), all.data(), all.size_bytes());
        const AssetId texture = f.AddTexture("Levels", file);
        const AssetId quad = f.AddMesh("Quad", MakeQuad(-1.3f, 3.0f)); // 21 pixels for each repetition of 16 texels.
        f.AddInstance(quad, AssetId{}, {0.0, 0.0, -1.0});
        for (const MaterialAddressMode mode : kModes)
        {
            CAPTURE(static_cast<int>(mode));
            f.scene.materials[0] =
                f.AddMaterial("Levels" + std::to_string(static_cast<int>(mode)),
                              MaterialBuilder().Texture("BaseColorTexture", texture).Address(mode, mode));
            CHECK(f.Render(SceneDebugView::BaseColor).CountDifferent({255, 0, 0, 255}) == 0);
        }
    });
}
