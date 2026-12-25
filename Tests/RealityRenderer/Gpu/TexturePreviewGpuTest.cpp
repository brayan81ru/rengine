// SceneRenderer::AddTexturePreviewPass with textures whose texels are known.
#include "../../RealityCore/TestAssets.h"
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "RendererFixture.h"

#include <RealityRenderer/Preview/TexturePreviewProxy.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace reality;
using core::DxgiFormat;
using renderer::TexturePreviewChannel;
using Texel = std::array<std::uint8_t, 4>;

namespace
{

constexpr std::uint32_t kSize = 64;

int Encode(double linear)
{
    linear = std::clamp(linear, 0.0, 1.0);
    const double code = linear <= 0.0031308 ? linear * 12.92 : 1.055 * std::pow(linear, 1.0 / 2.4) - 0.055;
    return static_cast<int>(std::lround(code * 255.0));
}

double Decode(double code)
{
    return code <= 0.04045 ? code / 12.92 : std::pow((code + 0.055) / 1.055, 2.4);
}

struct PreviewFixture : RendererFixture
{
    explicit PreviewFixture(rhi::Device& usedDevice, nvrhi::Format format)
        : RendererFixture(usedDevice, format, kSize, kSize)
    {
        preview.size = glm::vec2(kSize);
    }

    template <class T>
    core::AssetId AddMips(const std::string& name, DxgiFormat format, std::uint32_t size, std::uint32_t mipCount,
                          const std::vector<T>& texels)
    {
        const auto bytes = std::as_bytes(std::span(texels));
        std::vector<std::byte> file =
            TestTexture::Build(TestTexture::Header(format, size, size, mipCount), bytes.size());
        std::memcpy(file.data() + sizeof(core::DdsFileHeader), bytes.data(), bytes.size());
        return AddTexture(name, file);
    }

    Image Show()
    {
        std::vector<std::vector<std::byte>> readbacks;
        RunFrame([&] { CHECK(sceneRenderer->ApplyAssets(scene.assets)); },
                 [&](rendercore::RenderGraph& frame) {
                     sceneRenderer->AddTexturePreviewPass(frame, preview, frame.ImportTexture("Output", *target));
                 },
                 std::span(std::addressof(target), 1), readbacks);
        scene.assets.Clear();
        return {kSize, kSize, std::move(readbacks[0])};
    }

    renderer::TexturePreviewProxy preview;
};

Image::Pixel Grey(int code)
{
    return {code, code, code, 255};
}

void CheckKnownTexture(rhi::Device& device, nvrhi::Format output)
{
    PreviewFixture f(device, output);
    // 4x4, 2x2 and 1x1. The columns of mip 0 differ, and so do the mips.
    std::vector<Texel> texels;
    for (int i = 0; i < 16; ++i)
    {
        texels.push_back({static_cast<std::uint8_t>(40 + i % 4 * 50), 100, 220, 128});
    }
    texels.insert(texels.end(), 4, Texel{10, 60, 110, 255});
    texels.push_back({200, 150, 90, 0});
    const std::uint32_t pipelines = f.pipelines.GetStats().readyCount;
    for (const DxgiFormat format : {DxgiFormat::R8G8B8A8Unorm, DxgiFormat::R8G8B8A8UnormSrgb})
    {
        CAPTURE(static_cast<int>(format));
        const bool isColor = format == DxgiFormat::R8G8B8A8UnormSrgb;
        f.preview = {};
        f.preview.size = glm::vec2(kSize);
        f.preview.texture = f.AddMips(isColor ? "Color" : "Data", format, 4, 3, texels);

        // As stored: the texels, without filter.
        Image image = f.Show();
        for (std::uint32_t column = 0; column < 4; ++column)
        {
            const Image::Pixel expected{40 + static_cast<int>(column) * 50, 100, 220, 255};
            CHECK(Image::IsClose(image.At(column * 16, 5), expected));
            CHECK(Image::IsClose(image.At(column * 16 + 15, 60), expected));
        }
        f.preview.mip = 1;
        CHECK(f.Show().CountDifferent({10, 60, 110, 255}) == 0);
        f.preview.mip = 9; // The last one.
        CHECK(f.Show().CountDifferent({200, 150, 90, 255}) == 0);
        const std::array<std::pair<TexturePreviewChannel, int>, 4> channels{
            {{TexturePreviewChannel::Red, 200}, {TexturePreviewChannel::Green, 150}, {TexturePreviewChannel::Blue, 90},
             {TexturePreviewChannel::Alpha, 0}}};
        for (const auto& [channel, code] : channels)
        {
            f.preview.channel = channel;
            CHECK(f.Show().CountDifferent(Grey(code)) == 0);
        }
        f.preview.mip = 0;
        CHECK(f.Show().CountDifferent(Grey(128)) == 0); // Alpha is a datum in both formats.

        // Half of the checkerboard, whose squares have 8 pixels.
        f.preview.channel = TexturePreviewChannel::Rgba;
        image = f.Show();
        const double alpha = 128.0 / 255.0;
        for (const std::uint32_t x : {0u, 8u})
        {
            const double checker = x == 0 ? 0.13 : 0.23;
            CHECK(std::abs(image.At(x, 0)[1] - Encode(checker + (Decode(100.0 / 255.0) - checker) * alpha)) <= 1);
        }
    }
    // One for both, and only since something is shown.
    CHECK(f.pipelines.GetStats().readyCount == pipelines + 1);
}

} // namespace

TEST_CASE("Texture preview: each mip and channel of a known texture")
{
    RunValidated([](rhi::Device& device) {
        CheckKnownTexture(device, nvrhi::Format::RGBA8_UNORM);
        CheckKnownTexture(device, nvrhi::Format::SRGBA8_UNORM);
    });
}

TEST_CASE("Texture preview: exposure of HDR, normals, place, repetition, filter and background")
{
    RunValidated([](rhi::Device& device) {
        PreviewFixture f(device, nvrhi::Format::RGBA8_UNORM);
        const int background = Encode(0.05);

        // Nothing to show, and nothing asked for.
        const std::uint32_t pipelines = f.pipelines.GetStats().readyCount;
        CHECK(f.Show().CountDifferent(Grey(background)) == 0);
        CHECK(f.pipelines.GetStats().readyCount == pipelines);

        const std::vector<std::uint16_t> half{0x3400, 0x3800, 0x4400, 0x3C00}; // 0.25, 0.5, 4, 1.
        f.preview.texture = f.AddMips("Hdr", DxgiFormat::R16G16B16A16Float, 1, 1, half);
        CHECK(f.Show().CountDifferent({Encode(0.25), Encode(0.5), 255, 255}) == 0);
        f.preview.exposureStops = -3.0f;
        CHECK(f.Show().CountDifferent({Encode(0.25 / 8.0), Encode(0.5 / 8.0), Encode(0.5), 255}) == 0);
        f.preview.exposureStops = 0.0f;

        // Leaning 0.6 to +X: Z is 0.8, whatever the blue channel says.
        const std::vector<Texel> normal{{204, 128, 0, 255}};
        f.preview.texture = f.AddTexture("Normal", 1, 1, normal);
        f.preview.channel = TexturePreviewChannel::Normal;
        CHECK(f.Show().CountDifferent({204, 128, 230, 255}) == 0);
        f.preview.channel = TexturePreviewChannel::Rgb;

        const std::vector<Texel> pair{{0, 0, 0, 255}, {200, 200, 200, 255}};
        f.preview.texture = f.AddTexture("Pair", 2, 1, pair);
        f.preview.origin = {16.0f, 8.0f};
        f.preview.size = {32.0f, 16.0f};
        Image image = f.Show();
        CHECK(Image::IsClose(image.At(15, 10), Grey(background)));
        CHECK(Image::IsClose(image.At(16, 8), Grey(0)));
        CHECK(Image::IsClose(image.At(47, 23), Grey(200)));
        CHECK(Image::IsClose(image.At(48, 23), Grey(background)));
        CHECK(Image::IsClose(image.At(47, 24), Grey(background)));
        f.preview.isTiled = true;
        image = f.Show();
        CHECK(Image::IsClose(image.At(15, 10), Grey(200)));
        CHECK(Image::IsClose(image.At(48, 60), Grey(0)));
        f.preview.isLinearFiltered = true;
        const int middle = f.Show().At(32, 10)[0];
        CHECK(middle > 90);
        CHECK(middle < 115);
    });
}

TEST_CASE("Tonemap: dithering keeps the mean of a color between two codes, and is still")
{
    RunValidated([](rhi::Device& device) {
        for (const nvrhi::Format format : {nvrhi::Format::RGBA8_UNORM, nvrhi::Format::SRGBA8_UNORM})
        {
            RendererFixture f(device, format, kSize, kSize);
            const ScopedCVar linear("r.Tonemap.Mode", std::int32_t{0});
            constexpr double kCode = 100.3;
            f.scene.camera->ev100 = std::log2(1.0f / 1.2f); // An exposure of 1.
            f.scene.environment.emplace().intensity = static_cast<float>(Decode(kCode / 255.0));
            const Image image = f.Render(renderer::SceneDebugView::None);
            CHECK(f.Render(renderer::SceneDebugView::None).bytes == image.bytes);
            double sum = 0.0;
            for (std::uint32_t y = 0; y < kSize; ++y)
            {
                for (std::uint32_t x = 0; x < kSize; ++x)
                {
                    const Image::Pixel pixel = image.At(x, y);
                    CHECK((pixel[0] == 100 || pixel[0] == 101));
                    CHECK((pixel[1] == pixel[0] && pixel[2] == pixel[0]));
                    sum += pixel[0];
                }
            }
            CHECK(std::abs(sum / (kSize * kSize) - kCode) < 0.1);
            const ScopedCVar dither("r.Tonemap.Dither", false);
            CHECK(f.Render(renderer::SceneDebugView::None).CountDifferent(Grey(100)) == 0);
        }
    });
}
