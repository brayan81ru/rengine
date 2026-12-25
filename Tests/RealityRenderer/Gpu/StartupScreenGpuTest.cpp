// The screen with the progress of the start: its bar, and the images of the game.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "SceneFixture.h"

#include <RealityRenderer/Startup/StartupScreen.h>
#include <RealityRenderer/Startup/StartupScreenProxy.h>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

using namespace reality;
using renderer::StartupScreenProxy;

namespace
{

constexpr std::uint32_t kWidth = 640;
constexpr std::uint32_t kHeight = 360;

nvrhi::TextureHandle CreateImage(SceneFixture& f, std::uint32_t width, std::uint32_t height,
                                 const std::array<std::uint8_t, 4>& color)
{
    nvrhi::TextureDesc desc;
    desc.width = width;
    desc.height = height;
    desc.format = nvrhi::Format::RGBA8_UNORM;
    desc.debugName = "StartupImage";
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    const nvrhi::TextureHandle texture = f.device.GetNvrhi().createTexture(desc);
    REQUIRE(texture);
    const std::vector<std::array<std::uint8_t, 4>> texels(std::size_t{width} * height, color);
    f.commands->open();
    f.commands->writeTexture(texture, 0, 0, texels.data(), std::size_t{width} * 4);
    f.commands->close();
    f.device.GetNvrhi().executeCommandList(f.commands);
    return texture;
}

Image Draw(SceneFixture& f, renderer::StartupScreen& screen, const StartupScreenProxy& proxy, nvrhi::Format format)
{
    const nvrhi::TextureHandle target = f.CreateTarget({kWidth, kHeight}, format);
    std::vector<std::vector<std::byte>> readbacks;
    f.RunFrame({}, [&](rendercore::RenderGraph& graph) { screen.AddPass(graph, proxy, graph.ImportTexture("Output", *target)); },
               std::span(&target, 1), readbacks);
    return {kWidth, kHeight, std::move(readbacks[0])};
}

} // namespace

TEST_CASE("Startup screen: the bar follows the progress, over the color or the images of the game")
{
    RunValidated([](rhi::Device& device) {
        for (const nvrhi::Format format : {nvrhi::Format::RGBA8_UNORM, nvrhi::Format::SRGBA8_UNORM})
        {
            SceneFixture f(device);
            const auto screen = renderer::StartupScreen::Create(device, f.pipelines, format);
            REQUIRE(screen);
            StartupScreenProxy proxy;
            proxy.style = renderer::StartupScreenStyle::FromCVars();
            proxy.style.barHeight = 0.02f;
            proxy.progress = 0.5f;
            const auto barY = static_cast<std::uint32_t>(proxy.style.barPosition * kHeight);
            const Image plain = Draw(f, *screen, proxy, format);
            CHECK(Image::IsClose(plain.At(10, 10), {0x0E, 0x0F, 0x12, 255}));
            CHECK(Image::IsClose(plain.At(kWidth / 2 - 60, barY), {0xE6, 0xE8, 0xEC, 255}));
            CHECK(Image::IsClose(plain.At(kWidth / 2 + 60, barY), {0x2A, 0x2D, 0x34, 255}));

            proxy.background = CreateImage(f, 64, 64, {255, 0, 0, 255});
            proxy.logo = CreateImage(f, 256, 64, {0, 255, 0, 255});
            const Image images = Draw(f, *screen, proxy, format);
            CHECK(Image::IsClose(images.At(10, 10), {255, 0, 0, 255}));
            const auto logoY = static_cast<std::uint32_t>(proxy.style.logoPosition * kHeight);
            CHECK(Image::IsClose(images.At(kWidth / 2 + 150, logoY), {0, 255, 0, 255})); // Four times wider than high.
            CHECK(Image::IsClose(images.At(kWidth / 2, logoY + 60), {255, 0, 0, 255}));
            CHECK(Image::IsClose(images.At(kWidth / 2 - 60, barY), {0xE6, 0xE8, 0xEC, 255}));
        }
    });
}
