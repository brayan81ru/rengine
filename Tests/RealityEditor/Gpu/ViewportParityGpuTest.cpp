// What the viewport of the editor shows is what the game shows: the same scene, camera and size give the same image.
#include "FakeInputSource.h"
#include "ValidatedDevice.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Config/ConfigSession.h>
#include <RealityCore/Config/ConfigSessionDesc.h>
#include <RealityCore/Input/InputSystem.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEditor/Viewport/EditorCamera.h>
#include <RealityEngine/Application/FrameProxy.h>
#include <RealityEngine/Application/FrameRenderer.h>
#include <RealityEngine/Application/IFrameCapture.h>
#include <RealityEngine/Game/GameScene.h>
#include <RealityEngine/Game/SceneAssets.h>
#include <RealityRHI/Resources/TextureReadback.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderer/Renderer/SceneRendererStats.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <thread>
#include <vector>

using namespace reality;

namespace
{

constexpr rhi::Extent2D kScene{640, 360};
constexpr rhi::Extent2D kEditorWindow{800, 600};
constexpr nvrhi::Format kFormat = nvrhi::Format::SBGRA8_UNORM;
constexpr int kFrames = 240; // For the loads and for the history of the traced shadows.

// The image of the scene of the frame that asks for it.
class SceneReadback final : public engine::IFrameCapture
{
public:
    explicit SceneReadback(rhi::Device& device)
        : m_readback(device)
    {
    }

    void Poll() override {}

    engine::FrameCaptureSource SelectSource(const engine::FrameProxy& proxy) override
    {
        return proxy.m_tag != 0 ? engine::FrameCaptureSource::Scene : engine::FrameCaptureSource::None;
    }

    void AddPass(rendercore::RenderGraph& graph, rendercore::RdgTextureId texture) override
    {
        rendercore::RdgPassBuilder pass = graph.AddPass("Parity", rendercore::RdgPassKind::Copy);
        pass.Flags(rendercore::RdgPassFlags::NeverCull);
        pass.Read(texture, rendercore::RdgAccess::CopyRead);
        pass.Execute([this, texture](const rendercore::RdgPassContext& context) {
            m_isRecorded = m_readback.Record(context.GetCommandList(), context.GetTexture(texture));
        });
    }

    void MarkSubmitted() override
    {
        if (m_isRecorded)
        {
            m_readback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
            m_isRecorded = false;
        }
    }

    std::vector<std::byte> Read()
    {
        std::vector<std::byte> texels(static_cast<std::size_t>(m_readback.GetLayout().GetByteSize()));
        REQUIRE(m_readback.Read(texels));
        return texels;
    }

private:
    rhi::TextureReadback m_readback;
    bool m_isRecorded = false;
};

// Draws kFrames of the scene that extract gives, and returns the image of the last one.
std::vector<std::byte> Draw(rhi::Device& device, core::ThreadPool& workers, rhi::Extent2D window,
                            renderer::ImGuiTextureId image,
                            const std::function<void(renderer::SceneProxy&)>& extract)
{
    const bool isEditor = image != renderer::ImGuiTextureId::Invalid;
    auto renderer = engine::FrameRenderer::Create(device, kFormat, REALITY_SHADER_OUTPUT_DIR, workers, isEditor);
    REQUIRE(renderer);
    REQUIRE(renderer->FinishCreation());
    SceneReadback readback(device);
    renderer->AddCapture(readback);
    const nvrhi::TextureHandle target = device.GetNvrhi().createTexture(
        nvrhi::TextureDesc()
            .setWidth(window.width)
            .setHeight(window.height)
            .setFormat(kFormat)
            .setIsRenderTarget(true)
            .setInitialState(nvrhi::ResourceStates::RenderTarget)
            .setKeepInitialState(true)
            .setDebugName("Parity target"));
    rhi::FramesInFlight frames(device);
    engine::FrameProxy proxy;
    for (int i = 1; i <= kFrames; ++i)
    {
        REQUIRE(frames.Begin());
        renderer->BeginFrame(frames);
        extract(proxy.m_scene);
        proxy.m_sceneExtent = kScene;
        proxy.m_sceneImage = image;
        proxy.m_tag = i == kFrames ? 1 : 0;
        REQUIRE(renderer->ApplyResources(proxy));
        REQUIRE(renderer->Draw(*target, 1, proxy));
        frames.End();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    CHECK(device.WaitIdle());
    CHECK(renderer->GetSceneStats().draws > 0);
    return readback.Read();
}

} // namespace

TEST_CASE("The viewport of the editor shows the image of the game")
{
    // The settings of the project, as both applications read them.
    core::ConfigSessionDesc config;
    config.m_projectFile = std::filesystem::path(REALITY_PROJECT_DIR) / "ProjectSettings" / "Engine.ini";
    config.m_scalabilityFile = std::filesystem::path(REALITY_CONFIG_DIR) / "Scalability.ini";
    const core::ConfigSession session(core::CVarRegistry::Get(), config);

    RunValidated([](rhi::Device& device) {
        core::ThreadPool workers(core::ThreadPool::GetDefaultWorkerCount());

        std::vector<std::byte> edited;
        {
            const auto scene = editor::SceneSession::Create(REALITY_COOKED_DIR, workers);
            REQUIRE(scene);
            scene->Open(std::filesystem::path(REALITY_PROJECT_DIR) / "Assets" / "Scenes" / "Showcase.rscene");
            for (int i = 0; i < 2000 && scene->GetStatus() == editor::SceneSessionStatus::Opening; ++i)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                scene->Update();
            }
            REQUIRE(scene->GetStatus() == editor::SceneSessionStatus::Ready);
            editor::EditorCamera camera;
            REQUIRE(scene->GetStartPose(camera));
            camera.SetOptics(scene->GetViewOptics());
            edited = Draw(device, workers, kEditorWindow, static_cast<renderer::ImGuiTextureId>(renderer::kFirstExternalImGuiTexture),
                          [&](renderer::SceneProxy& proxy) {
                              scene->Update();
                              scene->Extract(camera, kScene, proxy);
                          });
        }

        std::vector<std::byte> played;
        {
            const auto assets = engine::SceneAssets::Create(REALITY_COOKED_DIR, workers);
            REQUIRE(assets);
            FakeInputSource source;
            core::InputSystem input(source);
            engine::GameScene game(*assets, input);
            game.Open("Scenes/Showcase.rscene");
            played = Draw(device, workers, kScene, renderer::ImGuiTextureId::Invalid,
                          [&](renderer::SceneProxy& proxy) {
                              assets->Update();
                              game.Update(std::chrono::steady_clock::now());
                              game.Extract(kScene, proxy);
                          });
            CHECK(game.GetStatus() == engine::GameSceneStatus::Running);
        }

        REQUIRE(edited.size() == std::size_t{kScene.width} * kScene.height * 4);
        REQUIRE(played.size() == edited.size());
        std::size_t different = 0;
        std::uint64_t total = 0;
        std::uint64_t brightness = 0;
        for (std::size_t i = 0; i < edited.size(); i += 4)
        {
            int largest = 0;
            for (std::size_t channel = 0; channel < 3; ++channel)
            {
                const int a = std::to_integer<int>(edited[i + channel]);
                const int b = std::to_integer<int>(played[i + channel]);
                largest = std::max(largest, std::abs(a - b));
                brightness += static_cast<std::uint64_t>(b);
            }
            total += static_cast<std::uint64_t>(largest);
            different += largest > 4 ? 1u : 0u;
        }
        const std::size_t pixels = edited.size() / 4;
        const double meanDifference = static_cast<double>(total) / static_cast<double>(pixels);
        MESSAGE("Mean difference " << meanDifference << ", pixels over 4 levels " << different << " of " << pixels);
        CHECK(brightness / (pixels * 3) > 10); // Not a black frame.
        // The tolerance of the temporal noise.
        CHECK(meanDifference < 0.5);
        CHECK(different < pixels / 200);
    });
}
