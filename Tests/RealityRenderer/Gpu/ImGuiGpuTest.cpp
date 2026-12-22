// ImGuiRenderer with proxies made by hand, over a black image. This module does not have Dear ImGui.
#include "../../RealityRHI/Gpu/ScopedCVar.h"
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "SceneFixture.h"

#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Resources/TextureReadback.h>
#include <RealityRenderCore/RDG/RdgCompileOptions.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderer/ImGui/ImGuiProxy.h>
#include <RealityRenderer/ImGui/ImGuiRenderer.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

using namespace reality;
using renderer::ImGuiProxy;
using renderer::ImGuiTextureId;

namespace
{

using Color = std::array<std::uint8_t, 4>;

constexpr std::uint32_t kSize = 64;
constexpr Image::Pixel kBlack{0, 0, 0, 255};
constexpr Image::Pixel kWhite{255, 255, 255, 255};
constexpr Color kOpaqueWhite{255, 255, 255, 255};
constexpr ImGuiTextureId kFont{1}; // White, as the pixel that Dear ImGui uses for what has no texture.

struct ImGuiFixture : SceneFixture
{
    explicit ImGuiFixture(rhi::Device& usedDevice, nvrhi::Format format = nvrhi::Format::RGBA8_UNORM,
                          rhi::Extent2D extent = {kSize, kSize})
        : SceneFixture(usedDevice)
        , target(CreateTarget(extent, format))
        , imgui(renderer::ImGuiRenderer::Create(usedDevice, pipelines, *tables, samplers, format))
    {
        REQUIRE(target);
        REQUIRE(imgui);
        proxy.displaySize = {static_cast<float>(extent.width), static_cast<float>(extent.height)};
        SetTexture(kFont, 1, 1, std::vector<Color>{kOpaqueWhite});
    }

    void SetTexture(ImGuiTextureId id, std::uint32_t width, std::uint32_t height, const std::vector<Color>& texels)
    {
        const auto bytes = std::as_bytes(std::span(texels));
        proxy.textures.push_back({id, width, height, {bytes.begin(), bytes.end()}});
    }

    void ReleaseTexture(ImGuiTextureId id) { proxy.textures.push_back({.id = id, .pixels = {}}); }

    // rect and clip: left, top, right and bottom. right: the color of that side, if it is not the same.
    renderer::ImGuiDraw& AddQuad(const glm::vec4& rect, const Color& color, ImGuiTextureId texture = kFont)
    {
        return AddQuad(rect, color, color, texture);
    }

    renderer::ImGuiDraw& AddQuad(const glm::vec4& rect, const Color& left, const Color& right, ImGuiTextureId texture)
    {
        const auto pack = [](const Color& color) {
            return std::uint32_t{color[0]} | std::uint32_t{color[1]} << 8 | std::uint32_t{color[2]} << 16
                | std::uint32_t{color[3]} << 24;
        };
        const auto first = static_cast<std::uint32_t>(proxy.vertices.size());
        const auto firstIndex = static_cast<std::uint32_t>(proxy.indices.size());
        proxy.vertices.push_back({rect.x, rect.y, 0.0f, 0.0f, pack(left)});
        proxy.vertices.push_back({rect.z, rect.y, 1.0f, 0.0f, pack(right)});
        proxy.vertices.push_back({rect.z, rect.w, 1.0f, 1.0f, pack(right)});
        proxy.vertices.push_back({rect.x, rect.w, 0.0f, 1.0f, pack(left)});
        for (const std::uint32_t index : {0u, 1u, 2u, 0u, 2u, 3u})
        {
            proxy.indices.push_back(first + index);
        }
        const glm::vec2 end = proxy.displayPosition + proxy.displaySize;
        return proxy.draws.emplace_back(renderer::ImGuiDraw{
            {proxy.displayPosition.x, proxy.displayPosition.y, end.x, end.y}, texture, firstIndex, 6});
    }

    void Declare(rendercore::RenderGraph& frame)
    {
        const rendercore::RdgTextureId output = frame.ImportTexture("Output", *target);
        rendercore::RdgPassBuilder clear = frame.AddPass("Clear", rendercore::RdgPassKind::Raster);
        clear.Color({.texture = output,
                     .load = rendercore::RdgLoad::Clear,
                     .clearColor = nvrhi::Color(0.0f, 0.0f, 0.0f, 1.0f)});
        clear.Execute([](const rendercore::RdgPassContext&) {});
        imgui->AddPass(frame, proxy, output);
    }

    // Draws the proxy and empties it, except its display.
    Image Render()
    {
        std::vector<std::vector<std::byte>> readbacks;
        RunFrame([&] { CHECK(imgui->ApplyTextures(proxy)); }, [&](rendercore::RenderGraph& frame) { Declare(frame); },
                 std::span(std::addressof(target), 1), readbacks);
        NextFrame();
        return {target->getDesc().width, target->getDesc().height, std::move(readbacks[0])};
    }

    // The same without waiting for the GPU.
    std::unique_ptr<rhi::TextureReadback> Submit()
    {
        REQUIRE(frames.Begin());
        tables->BeginFrame(frames);
        pipelines.Update();
        CHECK(imgui->ApplyTextures(proxy));
        graph.Reset();
        Declare(graph);
        compiler.Compile(graph, rendercore::RdgCompileOptions::FromCVars(), compiled);
        commands->open();
        REQUIRE(executor.Execute(graph, compiled, *commands));
        auto readback = std::make_unique<rhi::TextureReadback>(device);
        REQUIRE(readback->Record(*commands, *target));
        commands->close();
        device.GetNvrhi().executeCommandList(commands);
        readback->MarkSubmitted(nvrhi::CommandQueue::Graphics);
        frames.End();
        NextFrame();
        return readback;
    }

    void NextFrame()
    {
        const glm::vec2 position = proxy.displayPosition;
        const glm::vec2 size = proxy.displaySize;
        proxy.Clear();
        proxy.displayPosition = position;
        proxy.displaySize = size;
    }

    std::uint32_t CountPasses(std::string_view name) const
    {
        const auto passes = graph.GetPasses();
        return static_cast<std::uint32_t>(
            std::count_if(passes.begin(), passes.end(), [&](const auto& pass) { return pass.name == name; }));
    }

    nvrhi::TextureHandle target;
    std::unique_ptr<renderer::ImGuiRenderer> imgui;
    ImGuiProxy proxy;
};

// Every pixel: white from left to right and from top to bottom, and black outside.
void CheckWhiteRect(const Image& image, std::uint32_t left, std::uint32_t top, std::uint32_t right,
                    std::uint32_t bottom)
{
    std::uint32_t wrong = 0;
    for (std::uint32_t y = 0; y < image.height; ++y)
    {
        for (std::uint32_t x = 0; x < image.width; ++x)
        {
            const bool isInside = x >= left && x < right && y >= top && y < bottom;
            wrong += Image::IsClose(image.At(x, y), isInside ? kWhite : kBlack) ? 0u : 1u;
        }
    }
    CHECK(wrong == 0);
}

} // namespace

TEST_CASE("ImGui: color, opacity and order, with the blend of each kind of format")
{
    RunValidated([](rhi::Device& device) {
        for (const bool isSrgb : {false, true})
        {
            CAPTURE(isSrgb);
            ImGuiFixture f(device, isSrgb ? nvrhi::Format::SRGBA8_UNORM : nvrhi::Format::RGBA8_UNORM);
            constexpr ImGuiTextureId kGray{2};
            constexpr ImGuiTextureId kHalf{3};
            f.SetTexture(kGray, 1, 1, {{188, 188, 188, 255}}); // 0.5 linear.
            f.SetTexture(kHalf, 1, 1, {{255, 255, 255, 128}});
            f.AddQuad({0.0f, 0.0f, 16.0f, 16.0f}, {200, 100, 30, 255});
            f.AddQuad({16.0f, 0.0f, 32.0f, 16.0f}, kOpaqueWhite, kGray);
            f.AddQuad({32.0f, 0.0f, 48.0f, 16.0f}, {188, 255, 0, 255}, kGray);
            f.AddQuad({0.0f, 16.0f, 16.0f, 32.0f}, {255, 0, 0, 128});
            f.AddQuad({16.0f, 16.0f, 32.0f, 32.0f}, kOpaqueWhite, kHalf);
            f.AddQuad({32.0f, 16.0f, 48.0f, 32.0f}, {255, 255, 255, 128}, kHalf);
            f.AddQuad({48.0f, 16.0f, 64.0f, 32.0f}, {255, 255, 255, 0});
            // The last one is on top.
            f.AddQuad({0.0f, 32.0f, 32.0f, 48.0f}, {0, 0, 255, 255});
            f.AddQuad({8.0f, 32.0f, 32.0f, 48.0f}, {0, 255, 0, 255});
            f.AddQuad({16.0f, 32.0f, 32.0f, 48.0f}, {255, 0, 0, 128});
            f.AddQuad({0.0f, 48.0f, 64.0f, 64.0f}, {0, 0, 0, 255}, kOpaqueWhite, kFont);
            const Image image = f.Render();
            // Opaque colors are the same codes in every format.
            CHECK(Image::IsClose(image.At(8, 8), {200, 100, 30, 255}));
            CHECK(Image::IsClose(image.At(24, 8), {188, 188, 188, 255}));
            CHECK(Image::IsClose(image.At(40, 8), {137, 188, 0, 255})); // 0.25 linear is the code 137.
            CHECK(Image::IsClose(image.At(56, 8), kBlack));
            const int half = isSrgb ? 188 : 128;
            const int quarter = isSrgb ? 137 : 64;
            CHECK(Image::IsClose(image.At(8, 24), {half, 0, 0, 255}));
            CHECK(Image::IsClose(image.At(24, 24), {half, half, half, 255}));
            CHECK(Image::IsClose(image.At(40, 24), {quarter, quarter, quarter, 255}));
            CHECK(Image::IsClose(image.At(56, 24), kBlack));
            CHECK(Image::IsClose(image.At(4, 40), {0, 0, 255, 255}));
            CHECK(Image::IsClose(image.At(12, 40), {0, 255, 0, 255}));
            CHECK(Image::IsClose(image.At(24, 40), {half, isSrgb ? 187 : 127, 0, 255}));
            for (std::uint32_t x = 0; x < kSize; ++x)
            {
                const int code = static_cast<int>((static_cast<float>(x) + 0.5f) / 64.0f * 255.0f + 0.5f);
                CHECK(Image::IsClose(image.At(x, 56), {code, code, code, 255}));
            }
        }
    });
}

TEST_CASE("ImGui: a texel for each pixel is exact")
{
    RunValidated([](rhi::Device& device) {
        ImGuiFixture f(device);
        std::vector<Color> texels;
        for (int i = 0; i < 15; ++i)
        {
            texels.push_back({static_cast<std::uint8_t>(i * 16), static_cast<std::uint8_t>(255 - i * 16), 7, 255});
        }
        f.SetTexture(ImGuiTextureId{9}, 5, 3, texels);
        f.AddQuad({20.0f, 30.0f, 25.0f, 33.0f}, kOpaqueWhite, ImGuiTextureId{9});
        const Image image = f.Render();
        for (std::uint32_t i = 0; i < 15; ++i)
        {
            CHECK(Image::IsClose(image.At(20 + i % 5, 30 + i / 5), {texels[i][0], texels[i][1], texels[i][2], 255}));
        }
        CHECK(image.CountDifferent(kBlack) == 15);
    });
}

TEST_CASE("ImGui: nothing is drawn out of the clip, which is exact")
{
    RunValidated([](rhi::Device& device) {
        ImGuiFixture f(device);
        const glm::vec4 everything(-500.0f, -500.0f, 500.0f, 500.0f);
        f.AddQuad(everything, kOpaqueWhite).clip = {10.0f, 20.0f, 30.0f, 41.0f};
        CheckWhiteRect(f.Render(), 10, 20, 30, 41);
        // The pixels whose center is inside.
        f.AddQuad(everything, kOpaqueWhite).clip = {10.4f, 20.6f, 30.4f, 40.6f};
        CheckWhiteRect(f.Render(), 10, 21, 30, 41);
        // It may be larger than the output.
        f.AddQuad(everything, kOpaqueWhite).clip = {-8192.0f, -3.0f, 5.0f, 8192.0f};
        CheckWhiteRect(f.Render(), 0, 0, 5, kSize);
        // Each draw has its own, and an empty one, inverted or outside draws nothing.
        f.AddQuad(everything, {255, 0, 0, 255}).clip = {5.0f, 5.0f, 5.0f, 60.0f};
        f.AddQuad(everything, {255, 0, 0, 255}).clip = {30.0f, 5.0f, 20.0f, 60.0f};
        f.AddQuad(everything, {255, 0, 0, 255}).clip = {64.0f, 0.0f, 90.0f, 60.0f};
        f.AddQuad(everything, kOpaqueWhite).clip = {40.0f, 0.0f, 50.0f, 10.0f};
        f.AddQuad({42.0f, 2.0f, 44.0f, 40.0f}, kOpaqueWhite);
        f.AddQuad(everything, {0, 0, 0, 255}).clip = {42.0f, 10.0f, 44.0f, 40.0f};
        CheckWhiteRect(f.Render(), 40, 0, 50, 10);
    });
}

TEST_CASE("ImGui: the display is scaled to the output, and may start anywhere")
{
    RunValidated([](rhi::Device& device) {
        ImGuiFixture f(device, nvrhi::Format::SRGBA8_UNORM, {128, 96});
        f.proxy.displayPosition = {100.0f, -50.0f};
        f.proxy.displaySize = {64.0f, 32.0f};
        f.AddQuad({110.0f, -40.0f, 120.0f, -30.0f}, kOpaqueWhite);
        CheckWhiteRect(f.Render(), 20, 30, 40, 60);
        f.AddQuad({0.0f, -200.0f, 500.0f, 200.0f}, kOpaqueWhite).clip = {110.0f, -40.0f, 120.0f, -30.0f};
        CheckWhiteRect(f.Render(), 20, 30, 40, 60);
        f.AddQuad({100.0f, -50.0f, 164.0f, -18.0f}, kOpaqueWhite);
        CheckWhiteRect(f.Render(), 0, 0, 128, 96);
        // Smaller than the display.
        f.proxy.displaySize = {256.0f, 192.0f};
        f.AddQuad({120.0f, -30.0f, 140.0f, -10.0f}, kOpaqueWhite).clip = {120.0f, -30.0f, 136.0f, 142.0f};
        CheckWhiteRect(f.Render(), 10, 10, 18, 20);
    });
}

TEST_CASE("ImGui: textures are created, replaced and released with frames in flight")
{
    RunValidated([](rhi::Device& device) {
        // Fewer than the textures created, so that they only fit if their indices are given back.
        const ScopedCVar tableSize("r.Bindless.MaxTextures", std::int32_t{16});
        const ScopedCVar framesInFlight("r.FramesInFlight", std::int32_t{3});
        ImGuiFixture f(device);
        constexpr std::uint32_t kFrames = 48;
        constexpr ImGuiTextureId kAtlas{2};
        const auto getColor = [](std::uint32_t frame) {
            return Color{static_cast<std::uint8_t>(frame * 5), static_cast<std::uint8_t>(255 - frame * 5), 90, 255};
        };
        std::vector<std::unique_ptr<rhi::TextureReadback>> readbacks;
        for (std::uint32_t frame = 0; frame < kFrames; ++frame)
        {
            // The whole atlas, in every frame that uses it.
            f.SetTexture(kAtlas, 256, 256, std::vector<Color>(256 * 256, getColor(frame)));
            f.AddQuad({0.0f, 0.0f, 32.0f, 64.0f}, kOpaqueWhite, kAtlas);
            // One that is only used in one frame.
            const ImGuiTextureId temporary{100 + frame};
            f.SetTexture(temporary, 2, 2, std::vector<Color>(4, getColor(kFrames - frame)));
            f.AddQuad({32.0f, 0.0f, 64.0f, 32.0f}, kOpaqueWhite, temporary);
            if (frame > 0)
            {
                const ImGuiTextureId previous{99 + frame};
                f.ReleaseTexture(previous);
                f.AddQuad({32.0f, 32.0f, 64.0f, 64.0f}, kOpaqueWhite, previous); // No longer there.
            }
            readbacks.push_back(f.Submit());
        }
        REQUIRE(device.WaitIdle());
        for (std::uint32_t frame = 0; frame < kFrames; ++frame)
        {
            CAPTURE(frame);
            Image image{kSize, kSize, {}};
            image.bytes.resize(static_cast<std::size_t>(readbacks[frame]->GetLayout().GetByteSize()));
            REQUIRE(readbacks[frame]->Read(image.bytes));
            const auto toPixel = [](const Color& color) {
                return Image::Pixel{color[0], color[1], color[2], color[3]};
            };
            CHECK(Image::IsClose(image.At(16, 32), toPixel(getColor(frame))));
            CHECK(Image::IsClose(image.At(48, 16), toPixel(getColor(kFrames - frame))));
            CHECK(Image::IsClose(image.At(48, 48), kBlack));
        }

        // Released while the GPU may be using them.
        f.AddQuad({0.0f, 0.0f, 64.0f, 64.0f}, kOpaqueWhite, kAtlas);
        const auto last = f.Submit();
        f.imgui.reset();
        REQUIRE(device.WaitIdle());
        Image image{kSize, kSize, {}};
        image.bytes.resize(static_cast<std::size_t>(last->GetLayout().GetByteSize()));
        REQUIRE(last->Read(image.bytes));
        CHECK(Image::IsClose(image.At(32, 32), {(kFrames - 1) * 5, 255 - (kFrames - 1) * 5, 90, 255}));
    });
}

TEST_CASE("ImGui: draws without their texture are left out, and nothing is declared if there is nothing to draw")
{
    RunValidated([](rhi::Device& device) {
        ImGuiFixture f(device);
        const auto checkNothing = [&] {
            CHECK(f.Render().CountDifferent(kBlack) == 0);
            CHECK(f.CountPasses("ImGui") == 0);
            CHECK(f.CountPasses("UploadDynamicBuffer") == 0);
        };
        checkNothing();
        const glm::vec4 everything(0.0f, 0.0f, 64.0f, 64.0f);
        f.AddQuad(everything, kOpaqueWhite, ImGuiTextureId::Invalid);
        f.AddQuad(everything, kOpaqueWhite, ImGuiTextureId{77});
        checkNothing();

        // Not valid: too large, and without all its texels.
        const std::uint32_t tooLarge = device.GetCaps().maxTextureSize2D + 1;
        f.SetTexture(ImGuiTextureId{5}, tooLarge, 1, std::vector<Color>(tooLarge, kOpaqueWhite));
        f.SetTexture(ImGuiTextureId{6}, 2, 2, std::vector<Color>(3, kOpaqueWhite));
        f.ReleaseTexture(ImGuiTextureId{78}); // Never created.
        f.AddQuad(everything, kOpaqueWhite, ImGuiTextureId{5});
        f.AddQuad(everything, kOpaqueWhite, ImGuiTextureId{6});
        checkNothing();

        // The others are drawn.
        f.AddQuad(everything, {255, 0, 0, 255}, ImGuiTextureId{5});
        f.AddQuad({8.0f, 8.0f, 16.0f, 16.0f}, kOpaqueWhite);
        f.AddQuad(everything, {255, 0, 0, 255}, ImGuiTextureId{77});
        CheckWhiteRect(f.Render(), 8, 8, 16, 16);
        CHECK(f.CountPasses("ImGui") == 1);

        f.AddQuad(everything, kOpaqueWhite);
        f.proxy.displaySize = glm::vec2(0.0f); // Minimized.
        checkNothing();
        f.proxy.displaySize = glm::vec2(64.0f);
        f.ReleaseTexture(kFont);
        f.AddQuad(everything, kOpaqueWhite);
        checkNothing();
    });
}

TEST_CASE("ImGui: there is room for many vertices, with indices of 32 bits")
{
    RunValidated([](rhi::Device& device) {
        ImGuiFixture f(device);
        // More than the initial capacity several times. Only the last one is seen.
        for (const int count : {1, 3000, 30000, 2})
        {
            CAPTURE(count);
            for (int i = 0; i < count; ++i)
            {
                f.AddQuad({0.0f, 0.0f, 1.0f, 1.0f}, kOpaqueWhite);
            }
            // As few draws as Dear ImGui makes.
            f.proxy.draws.resize(1);
            f.proxy.draws[0].indexCount = static_cast<std::uint32_t>(f.proxy.indices.size());
            f.AddQuad({0.0f, 0.0f, 1.0f, 1.0f}, {0, 0, 0, 255});
            f.AddQuad({32.0f, 32.0f, 40.0f, 40.0f}, kOpaqueWhite);
            CheckWhiteRect(f.Render(), 32, 32, 40, 40);
        }
    });
}
