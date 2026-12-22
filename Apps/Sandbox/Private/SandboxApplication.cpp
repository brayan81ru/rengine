#include "SandboxApplication.h"

#include "AssetShowcase.h"
#include "ControlsHelp.h"
#include "DebugViewControl.h"
#include "GraphicsContext.h"
#include "SandboxController.h"
#include "SandboxFrameRenderer.h"
#include "SandboxLog.h"
#include "SandboxPaths.h"
#include "SandboxRenderer.h"
#include "SandboxScene.h"
#include "StatusReport.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Input/InputSystem.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Device/PipelineCacheFile.h>
#include <RealityRHI/Platform/Window.h>
#include <RealityRHI/Platform/WindowSystem.h>
#include <RealityRHI/Swapchain/Swapchain.h>
#include <RealityRenderCore/RenderThread/RenderThread.h>

#include <algorithm>
#include <thread>

namespace reality::sandbox
{

namespace
{

core::CVar<std::int32_t> CVarExitAfterFrames("sys.Sandbox.ExitAfterFrames", 0,
                                             "Quits after this many frames. 0: never.");
core::CVar<std::int32_t> CVarIdleSleep("sys.Sandbox.IdleSleep", 10,
                                       "Milliseconds of pause when nothing can be presented.");
core::CVar<float> CVarMaxTimeStep("sys.Sandbox.MaxTimeStep", 0.1f, "Longest frame time used, in seconds.");
core::CVar<float> CVarTitleInterval("sys.Sandbox.TitleInterval", 0.1f,
                                    "Seconds between updates of the window title.");
core::CVar<std::int32_t> CVarView("sys.Sandbox.View", 0, "Shown at the start: 0 the 3D scene, 1 the 2D view.");
core::CVar<bool> CVarRequireScene("sys.Sandbox.RequireScene", false,
                                  "Fails if no frame showed the 3D scene, for unattended runs.");

constexpr std::string_view kVSyncName = "r.Swapchain.VSync";
constexpr std::int32_t kVSyncModes = 3;

} // namespace

SandboxApplication::SandboxApplication(core::CVarRegistry& registry,
                                       rhi::DeviceMessageCounters& counters) noexcept
    : m_registry(registry)
    , m_counters(counters)
{
}

SandboxApplication::~SandboxApplication() = default;

SandboxExitCode SandboxApplication::Run(const SandboxPaths& paths)
{
    const SandboxExitCode initialized = Initialize(paths);
    return initialized == SandboxExitCode::Success ? RunLoop() : initialized;
}

SandboxExitCode SandboxApplication::Initialize(const SandboxPaths& paths)
{
    SandboxExitCode failure = SandboxExitCode::Failure;
    m_graphics = GraphicsContext::Create(m_counters, failure);
    if (!m_graphics)
    {
        return failure;
    }
    rhi::Device& device = m_graphics->GetDevice();
    // Before any pipeline is created.
    if (const std::filesystem::path file = SandboxPaths::GetPipelineCache(); !file.empty())
    {
        m_pipelineCache = std::make_unique<rhi::PipelineCacheFile>(device, file);
        m_pipelineCache->Load();
    }
    m_workers = std::make_unique<core::ThreadPool>(core::ThreadPool::GetDefaultWorkerCount());
    m_renderer = SandboxRenderer::Create(device, m_graphics->GetSwapchain().GetFormat(),
                                         paths.GetShaderDirectory(), *m_workers);
    if (!m_renderer)
    {
        return SandboxExitCode::Failure;
    }
    // Already now, so that a crash does not lose what was compiled. A failure is logged and changes nothing.
    if (m_pipelineCache)
    {
        m_pipelineCache->Save();
    }
    m_input = std::make_unique<core::InputSystem>(m_graphics->GetWindowSystem().GetInputSource());
    m_scene = SandboxScene::Create(paths.GetAssetDirectory(), *m_workers, *m_input);
    const bool is2D = !m_scene || CVarView.Get() == static_cast<std::int32_t>(SandboxView::Overlay2D);
    m_controller = std::make_unique<SandboxController>(m_renderer->GetTextureCount(),
                                                       is2D ? SandboxView::Overlay2D : SandboxView::Scene);

    StatusReport::LogCapabilities(device.GetCaps());
    StatusReport::LogSettings(m_registry);
    ControlsHelp::Log();
    // In the background: each asset is logged by the frame that finds it loaded. Without them the demo goes on.
    m_assets = AssetShowcase::Create(paths.GetAssetDirectory(), *m_workers);
    // Last: from here on, what submits to the device belongs to its thread.
    m_frameRenderer = std::make_unique<SandboxFrameRenderer>(*m_graphics, *m_renderer);
    m_renderThread = std::make_unique<rendercore::RenderThread>();
    return SandboxExitCode::Success;
}

SandboxExitCode SandboxApplication::RunLoop()
{
    m_previousFrame = Clock::now();
    m_nextTitle = m_previousFrame;
    std::uint64_t frameCount = 0;
    bool isRunning = true;
    while (isRunning && HandleRenderStatus())
    {
        // Waits for the Render Thread: the input is read after it, for lower latency.
        const rendercore::RenderFrame frame = m_renderThread->BeginFrame();
        isRunning = UpdateFrame(frame);
        if (isRunning)
        {
            m_renderThread->EndFrame([this, frame] { m_frameRenderer->Render(m_proxies.Read(frame)); });
        }
        else
        {
            m_renderThread->EndFrame([] {});
        }

        ++frameCount;
        const std::int32_t limit = CVarExitAfterFrames.Get();
        isRunning = isRunning && (limit <= 0 || frameCount < static_cast<std::uint64_t>(limit));
    }
    m_renderThread->Flush();
    // The last frames may have failed after the last check.
    if (m_frameRenderer->GetStatus() == rhi::SwapchainStatus::DeviceLost)
    {
        m_exitCode = SandboxExitCode::Failure;
    }
    m_graphics->GetDevice().WaitIdle();
    // The Render Thread is idle and runs nothing else.
    m_renderer->FinishCapture();
    if (m_pipelineCache)
    {
        m_pipelineCache->Save();
    }
    REALITY_LOG(LogSandbox, Info, "Closing after {} frames, {} presented", frameCount,
                m_frameRenderer->GetPresentedFrames());
    REALITY_LOG(LogSandbox, Info, "3D scene: {} frames with meshes and sky, the last with {} draws and {} triangles",
                m_frameRenderer->GetSceneFrames(), m_frameRenderer->GetDraws(), m_frameRenderer->GetTriangles());
    if (CVarRequireScene.Get() && m_frameRenderer->GetSceneFrames() == 0)
    {
        REALITY_LOG(LogSandbox, Error, "The 3D scene was never shown");
        return SandboxExitCode::Failure;
    }
    return m_exitCode;
}

bool SandboxApplication::HandleRenderStatus()
{
    switch (m_frameRenderer->GetStatus())
    {
    case rhi::SwapchainStatus::Ready:
        return true;
    case rhi::SwapchainStatus::Unavailable:
        std::this_thread::sleep_for(std::chrono::milliseconds(std::max(CVarIdleSleep.Get(), 0)));
        return true;
    case rhi::SwapchainStatus::SurfaceLost:
        // The swapchain is created and destroyed on the main thread, with the Render Thread idle.
        m_renderThread->Flush();
        m_renderer->ReleaseSwapchainResources();
        if (m_graphics->RecreateSwapchain())
        {
            m_frameRenderer->ResetStatus();
            return true;
        }
        break;
    case rhi::SwapchainStatus::DeviceLost:
        break;
    }
    m_exitCode = SandboxExitCode::Failure;
    return false;
}

bool SandboxApplication::UpdateFrame(const rendercore::RenderFrame& frame)
{
    rhi::Window& window = m_graphics->GetWindow();
    bool isCloseRequested = false;
    for (const rhi::WindowEvent& event : m_graphics->GetWindowSystem().PollEvents())
    {
        isCloseRequested |=
            event.window == window.GetId() && event.type == rhi::WindowEventType::CloseRequested;
    }
    m_input->Update();

    const Clock::time_point now = Clock::now();
    const float seconds = std::min(std::chrono::duration<float>(now - m_previousFrame).count(),
                                   std::max(CVarMaxTimeStep.Get(), 0.0f));
    m_previousFrame = now;

    if (isCloseRequested || !ProcessInput(seconds))
    {
        return false;
    }
    m_registry.DispatchChanges();
    UpdateTitle();
    if (m_assets)
    {
        m_assets->Update();
    }

    SandboxProxy& proxy = m_proxies.Write(frame);
    proxy.windowSize = window.GetSize();
    proxy.framebufferSize = window.GetFramebufferSize();
    proxy.state = m_controller->GetState();
    if (m_scene)
    {
        m_scene->Update(now);
        // Without an extent in the 2D view: the assets go on loading, and there is no camera.
        m_scene->Extract(proxy.state.view == SandboxView::Scene ? proxy.framebufferSize : rhi::Extent2D{},
                         proxy.scene);
    }
    return true;
}

bool SandboxApplication::ProcessInput(float seconds)
{
    for (std::size_t slot = 0; slot < core::InputSystem::kMaxGamepads; ++slot)
    {
        if (m_input->WasGamepadConnected(slot))
        {
            REALITY_LOG(LogSandbox, Info, "Gamepad {} connected: {}", slot, m_input->GetGamepadName(slot));
        }
        if (m_input->WasGamepadDisconnected(slot))
        {
            REALITY_LOG(LogSandbox, Info, "Gamepad {} disconnected", slot);
        }
    }

    rhi::Window& window = m_graphics->GetWindow();
    const SandboxCommands commands = m_controller->Update(*m_input, window.GetSize(), seconds);
    if (commands.toggleFullscreen)
    {
        window.SetMode(window.GetMode() == rhi::WindowMode::Windowed ? rhi::WindowMode::Fullscreen
                                                                     : rhi::WindowMode::Windowed);
    }
    if (commands.cycleVSync)
    {
        CycleVSync();
    }
    if (m_scene)
    {
        m_scene->SetCameraControl(m_controller->GetState().view == SandboxView::Scene);
        if (commands.resetCamera)
        {
            m_scene->ResetCamera();
        }
    }
    if (commands.cycleDebugView)
    {
        DebugViewControl::Cycle(m_registry);
    }
    if (commands.printControls)
    {
        ControlsHelp::Log();
    }
    return !commands.quit;
}

std::int32_t SandboxApplication::GetVSync() const
{
    const core::ICVar* cvar = m_registry.Find(kVSyncName);
    if (cvar == nullptr)
    {
        return 0;
    }
    const core::CVarValue value = cvar->GetValue();
    const std::int32_t* mode = std::get_if<std::int32_t>(&value);
    return mode != nullptr ? std::clamp(*mode, 0, kVSyncModes - 1) : 0;
}

void SandboxApplication::CycleVSync()
{
    const std::int32_t next = (GetVSync() + 1) % kVSyncModes;
    m_registry.Set(kVSyncName, core::CVarValue{next}, core::CVarLayer::Runtime);
    REALITY_LOG(LogSandbox, Info, "r.Swapchain.VSync = {}", next);
}

void SandboxApplication::UpdateTitle()
{
    const Clock::time_point now = Clock::now();
    if (now < m_nextTitle)
    {
        return;
    }
    m_nextTitle = now + std::chrono::duration_cast<Clock::duration>(
                            std::chrono::duration<float>(std::max(CVarTitleInterval.Get(), 0.0f)));
    const SandboxState& state = m_controller->GetState();
    const rhi::DeviceCaps& caps = m_graphics->GetDevice().GetCaps();
    std::string title =
        state.view == SandboxView::Scene
            ? StatusReport::MakeSceneTitle(caps, m_frameRenderer->GetDraws(), m_frameRenderer->GetTriangles(),
                                           DebugViewControl::GetName(m_registry), GetVSync())
            : StatusReport::MakeTitle(caps, state, m_renderer->GetTextureCount(),
                                      m_renderer->GetTextureIndex(state.selected), GetVSync());
    if (title != m_title)
    {
        m_title = std::move(title);
        m_graphics->GetWindow().SetTitle(m_title);
    }
}

} // namespace reality::sandbox
