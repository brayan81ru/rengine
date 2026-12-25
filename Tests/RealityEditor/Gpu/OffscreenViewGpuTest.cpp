// engine::OffscreenView: the second image of a frame is the one that a normal view of the same world gives, and the scene does
// not notice it.
#include "SceneReadback.h"
#include "ScopedCVar.h"
#include "ValidatedDevice.h"

#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEditor/Preview/PreviewStage.h>
#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEditor/Viewport/EditorCamera.h>
#include <RealityEngine/Application/FrameProxy.h>
#include <RealityEngine/Application/FrameRenderer.h>
#include <RealityEngine/Application/OffscreenImageExchange.h>
#include <RealityEngine/Application/OffscreenView.h>
#include <RealityEngine/RenderBridge/SceneExtractor.h>
#include <RealityRHI/Device/PipelineCreationBan.h>
#include <RealityRHI/Device/PipelineCreationMonitor.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

using namespace reality;

namespace
{

constexpr rhi::Extent2D kScene{640, 360};
constexpr rhi::Extent2D kThumbnail{128, 128};
constexpr nvrhi::Format kFormat = nvrhi::Format::SBGRA8_UNORM;
constexpr int kSettleFrames = 4; // The default of r.OffscreenView.SettleFrames.
constexpr int kSceneFrames = 40;

using Texels = std::vector<std::byte>;

Texels ToRgba(Texels texels)
{
    for (std::size_t i = 0; i < texels.size(); i += 4)
    {
        std::swap(texels[i], texels[i + 2]);
        texels[i + 3] = std::byte{255};
    }
    return texels;
}

// Pixels in which some channel differs by more than tolerance.
std::size_t CountDifferent(const Texels& a, const Texels& b, int tolerance)
{
    REQUIRE(a.size() == b.size());
    std::size_t different = 0;
    for (std::size_t i = 0; i < a.size(); i += 4)
    {
        int largest = 0;
        for (std::size_t channel = 0; channel < 4; ++channel)
        {
            largest = std::max(largest, std::abs(std::to_integer<int>(a[i + channel])
                                                 - std::to_integer<int>(b[i + channel])));
        }
        different += largest > tolerance ? 1u : 0u;
    }
    return different;
}

// The scene of the sample project and, out of sight, a material.
struct OffscreenFixture
{
    explicit OffscreenFixture(rhi::Device& usedDevice)
        : device(usedDevice)
        , session(editor::SceneSession::Create(REALITY_COOKED_DIR, workers))
        , renderer(engine::FrameRenderer::Create(device, kFormat, REALITY_SHADER_OUTPUT_DIR, workers, false, images))
        , readback(device)
        , frames(device)
    {
        REQUIRE(session);
        REQUIRE(renderer);
        REQUIRE(renderer->FinishCreation());
        renderer->AddCapture(readback);
        sceneTarget = CreateTarget(kScene);
        stageTarget = CreateTarget(kThumbnail);
        session->Open(std::filesystem::path(REALITY_PROJECT_DIR) / "Assets" / "Scenes" / "Showcase.rscene");
        for (int i = 0; i < 2000 && session->GetStatus() == editor::SceneSessionStatus::Opening; ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            session->Update();
        }
        REQUIRE(session->GetStatus() == editor::SceneSessionStatus::Ready);
        REQUIRE(session->GetStartPose(sceneCamera));
        sceneCamera.SetOptics(session->GetViewOptics());
        stage.ShowMaterial(core::AssetId::FromPath("Materials/PaintBlue.rmat"));
        stage.Update();
        stageCamera.Focus(glm::dvec3(stage.GetBounds().GetCenter()), 3.0);
        stageCamera.SetOptics(stage.GetOptics());
    }

    nvrhi::TextureHandle CreateTarget(rhi::Extent2D extent)
    {
        return device.GetNvrhi().createTexture(nvrhi::TextureDesc()
                                                   .setWidth(extent.width)
                                                   .setHeight(extent.height)
                                                   .setFormat(kFormat)
                                                   .setIsRenderTarget(true)
                                                   .setInitialState(nvrhi::ResourceStates::RenderTarget)
                                                   .setKeepInitialState(true)
                                                   .setDebugName("Offscreen test"));
    }

    // isStage: the stage as the scene, instead of the project's. offscreen: see OffscreenViewProxy.
    void Frame(bool isStage, bool isCaptured, std::uint64_t request, rhi::Extent2D extent = kThumbnail,
               std::optional<renderer::TexturePreviewProxy> texture = std::nullopt)
    {
        REQUIRE(frames.Begin());
        renderer->BeginFrame(frames);
        session->Update();
        const rhi::Extent2D sceneExtent = isStage ? kThumbnail : kScene;
        if (isStage)
        {
            session->ExtractPreview(stage.GetWorld(), stageCamera, sceneExtent, proxy.m_scene);
        }
        else
        {
            session->Extract(sceneCamera, sceneExtent, proxy.m_scene);
        }
        proxy.m_scene.view.key = key;
        proxy.m_sceneExtent = sceneExtent;
        proxy.m_tag = isCaptured ? 1 : 0;
        proxy.m_offscreen.Clear();
        if (request != 0)
        {
            const engine::LoadProgress progress =
                session->GetExtractor().ExtractView(stage.GetWorld(), proxy.m_offscreen.m_scene);
            CHECK(progress.m_failed == 0);
            proxy.m_offscreen.m_scene.camera = stageCamera.MakeProxy(kThumbnail);
            proxy.m_offscreen.m_request = request;
            proxy.m_offscreen.m_extent = extent;
            proxy.m_offscreen.m_isComplete = progress.m_pending == 0;
            proxy.m_offscreen.m_texture = texture;
        }
        REQUIRE(renderer->ApplyResources(proxy));
        const auto start = std::chrono::steady_clock::now();
        {
            const rhi::PipelineCreationBan ban;
            REQUIRE(renderer->Draw(isStage ? *stageTarget : *sceneTarget, isStage ? 2 : sceneGeneration, proxy));
        }
        drawMilliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        frames.End();
        if (std::optional<engine::OffscreenImage> taken = images.Take())
        {
            image = std::move(taken);
        }
    }

    // Until the image of the request arrives. The scene goes on.
    engine::OffscreenImage WaitForImage(std::uint64_t request, rhi::Extent2D extent = kThumbnail,
                                        std::optional<renderer::TexturePreviewProxy> texture = std::nullopt)
    {
        image.reset();
        for (int i = 0; i < 5000 && !image; ++i)
        {
            Frame(false, false, request, extent, texture);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE(image);
        CHECK(image->m_request == request);
        CHECK(image->m_extent == extent);
        return *std::exchange(image, std::nullopt);
    }

    // The last of count frames, without anything of the previous ones.
    Texels Capture(bool isStage, int count, std::uint64_t request)
    {
        ++key;
        for (int i = 1; i <= count; ++i)
        {
            Frame(isStage, i == count, request);
        }
        CHECK(device.WaitIdle());
        return readback.Read();
    }

    void WaitForLoads()
    {
        for (int i = 0; i < 5000; ++i)
        {
            Frame(false, false, 0);
            if (session->GetPendingAssets() == 0 && renderer->GetPipelines().GetStats().pendingCount == 0 && i > 20)
            {
                return;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        FAIL("The assets or the pipelines do not finish");
    }

    bool IsCreated() const { return renderer->GetOffscreenView().IsCreated(); }

    rhi::Device& device;
    core::ThreadPool workers{core::ThreadPool::GetDefaultWorkerCount()};
    engine::OffscreenImageExchange images;
    std::unique_ptr<editor::SceneSession> session;
    std::unique_ptr<engine::FrameRenderer> renderer;
    editortests::SceneReadback readback;
    rhi::FramesInFlight frames;
    nvrhi::TextureHandle sceneTarget;
    std::uint64_t sceneGeneration = 1;
    nvrhi::TextureHandle stageTarget;
    editor::PreviewStage stage;
    editor::EditorCamera sceneCamera;
    editor::EditorCamera stageCamera;
    engine::FrameProxy proxy;
    std::optional<engine::OffscreenImage> image; // The last one that arrived.
    std::uint64_t key = 1;
    double drawMilliseconds = 0.0;
};

} // namespace

TEST_CASE("An offscreen view gives the image of a normal one, and the scene does not change")
{
    bool isTraced = false;
    SUBCASE("cascades") {}
    SUBCASE("ray tracing")
    {
        isTraced = true;
    }
    CAPTURE(isTraced);
    const ScopedCVar rayTracing("r.RayTracing.Enabled", isTraced);
    const ScopedCVar retained("r.OffscreenView.RetainedFrames", std::int32_t{8});
    RunValidated([&](rhi::Device& device) {
        OffscreenFixture f(device);
        f.WaitForLoads();
        CHECK_FALSE(f.IsCreated());

        // A scene smaller than the window: the rest is cleared, without a hazard between the two writes.
        const nvrhi::TextureHandle window = f.sceneTarget;
        f.sceneTarget = f.CreateTarget({kScene.width + 16, kScene.height + 16});
        f.sceneGeneration = 3;
        f.Frame(false, false, 0);
        CHECK(device.WaitIdle());
        f.sceneTarget = window;
        f.sceneGeneration = 4;

        // Loads the stage. Its materials may need pipelines, which the workers create.
        CHECK(f.WaitForImage(1).m_pixels.size() == std::size_t{kThumbnail.width} * kThumbnail.height * 4);
        for (int i = 0; i < 8; ++i)
        {
            f.Frame(false, false, 0);
        }
        CHECK_FALSE(f.IsCreated());

        const std::uint32_t created = rhi::PipelineCreationMonitor::GetStats().created;
        const Texels normal = ToRgba(f.Capture(true, kSettleFrames, 0));
        const Texels settled = ToRgba(f.Capture(true, 200, 0));
        const Texels alone = f.Capture(false, kSceneFrames, 0);
        CHECK_FALSE(f.IsCreated());

        f.image.reset();
        const Texels accompanied = f.Capture(false, kSceneFrames, 2);
        REQUIRE(f.image);
        CHECK(f.image->m_request == 2);
        const Texels offscreen = std::exchange(f.image, std::nullopt)->m_pixels;
        MESSAGE("Pixels that differ from a normal view: " << CountDifferent(offscreen, normal, 0)
                                                          << "; over 4 levels from one of 200 frames: "
                                                          << CountDifferent(offscreen, settled, 4));
        CHECK(CountDifferent(offscreen, normal, 0) == 0);
        CHECK(CountDifferent(accompanied, alone, 0) == 0);

        // Again, with a new view, after an abandoned request.
        for (int i = 0; i < 8; ++i)
        {
            f.Frame(false, false, 0);
        }
        CHECK_FALSE(f.IsCreated());
        f.Frame(false, false, 3);
        MESSAGE("Milliseconds of the frame that creates the view: " << f.drawMilliseconds);
        CHECK(f.IsCreated());
        f.Frame(false, false, 3);
        MESSAGE("Milliseconds of the first one that draws it: " << f.drawMilliseconds);
        CHECK(f.WaitForImage(4).m_pixels == offscreen);
        CHECK(rhi::PipelineCreationMonitor::GetStats().created == created);
        CHECK(rhi::PipelineCreationMonitor::GetStats().banned == 0);

        // Impossible: it says so once, and the scene goes on.
        CHECK(f.WaitForImage(5, {1u << 20, 1}).m_pixels.empty());

        if (!isTraced)
        {
            renderer::TexturePreviewProxy texture;
            texture.size = glm::vec2(1.0f); // Out of sight: only the background.
            texture.origin = glm::vec2(-10.0f);
            texture.background = glm::vec3(1.0f, 0.0f, 0.0f);
            const Texels red = f.WaitForImage(6, kThumbnail, texture).m_pixels;
            REQUIRE_FALSE(red.empty());
            CHECK(std::to_integer<int>(red[0]) == 255);
            CHECK(std::to_integer<int>(red[2]) == 0);
        }
    });
}
