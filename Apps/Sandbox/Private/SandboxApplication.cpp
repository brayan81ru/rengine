#include "SandboxApplication.h"

#include "AssetShowcase.h"
#include "Benchmark/BenchmarkRecorder.h"
#include "Benchmark/BenchmarkRun.h"
#include "ControlsHelp.h"
#include "DebugViewControl.h"
#include "SandboxController.h"
#include "SandboxLog.h"
#include "SandboxPaths.h"
#include "SandboxScene.h"
#include "SceneSettings.h"
#include "SandboxTools.h"
#include "ShadowFilterControl.h"
#include "StatusReport.h"

#include <RealityCore/Formats/PipelineSetFormat.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Input/InputSystem.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEngine/Application/ApplicationFrame.h>
#include <RealityEngine/Application/ApplicationHost.h>
#include <RealityEngine/Application/FrameProxy.h>
#include <RealityEngine/Application/FrameReport.h>
#include <RealityEngine/Application/GraphicsHost.h>
#include <RealityEngine/Application/ImageCapture.h>
#include <RealityEngine/ImGui/ImGuiFrameDesc.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Platform/Window.h>
#include <RealityRHI/Platform/WindowSystem.h>

#include <algorithm>

namespace reality::sandbox
{

namespace
{

core::CVar<std::int32_t> CVarExitAfterFrames("sys.Sandbox.ExitAfterFrames", 0,
                                             "Quits after this many frames. 0: never.");
core::CVar<std::int32_t> CVarIdleSleep("sys.Sandbox.IdleSleep", 10,
                                       "Milliseconds of pause when nothing can be presented.");
core::CVar<float> CVarSunSpeed("sys.Sandbox.Sun.Speed", 15.0f, "Degrees per second of the Sun with the arrows.");
core::CVar<float> CVarMaxTimeStep("sys.Sandbox.MaxTimeStep", 0.1f, "Longest frame time used, in seconds.");
core::CVar<float> CVarTitleInterval("sys.Sandbox.TitleInterval", 0.1f,
                                    "Seconds between updates of the window title.");
core::CVar<bool> CVarRequireScene("sys.Sandbox.RequireScene", false,
                                  "Fails if no frame showed the 3D scene, for unattended runs.");

core::CVar<std::int32_t> CVarWidth("sys.Sandbox.Window.Width", 1280, "Initial width of the window.",
                                   core::CVarFlags::StartupOnly);
core::CVar<std::int32_t> CVarHeight("sys.Sandbox.Window.Height", 720, "Initial height of the window.",
                                    core::CVarFlags::StartupOnly);
core::CVar<bool> CVarFullscreen("sys.Sandbox.Window.Fullscreen", false, "Start in fullscreen.",
                                core::CVarFlags::StartupOnly);

constexpr std::int32_t kMinSide = 64;
constexpr std::int32_t kMaxSide = 16384;

// A BenchmarkFrame in engine::FrameProxy::m_tag, so that the Render Thread knows whose times it measures. Zero: none.
std::uint64_t MakeTag(const BenchmarkFrame& frame) noexcept
{
    return 1u | (frame.isMeasured ? 2u : 0u) | (static_cast<std::uint64_t>(frame.pass & 0xffu) << 2)
        | (static_cast<std::uint64_t>(frame.index) << 10);
}

BenchmarkFrame ReadTag(std::uint64_t tag) noexcept
{
    return {.pass = static_cast<std::size_t>((tag >> 2) & 0xffu),
            .index = static_cast<std::size_t>(tag >> 10),
            .isMeasured = (tag & 2u) != 0};
}

constexpr std::string_view kVSyncName = "r.Swapchain.VSync";
constexpr std::int32_t kVSyncModes = 3;
constexpr std::string_view kStatsName = "sys.Stats.Visible";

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
    const auto side = [](std::int32_t value) {
        return static_cast<std::uint32_t>(std::clamp(value, kMinSide, kMaxSide));
    };
    engine::ApplicationHostDesc desc;
    desc.m_window.title = "Reality Sandbox";
    desc.m_window.visible = false; // Shown with its first frames.
    desc.m_window.size = {side(CVarWidth.Get()), side(CVarHeight.Get())};
    desc.m_window.mode = CVarFullscreen.Get() ? rhi::WindowMode::Fullscreen : rhi::WindowMode::Windowed;
    desc.m_shaderDirectory = paths.GetShaderDirectory();
    desc.m_pipelineCacheDirectory = SandboxPaths::GetPipelineCacheDirectory();
    desc.m_pipelineListFile = paths.GetAssetDirectory() / core::PipelineSetFormat::kFileName;
    desc.m_idleMilliseconds = static_cast<std::uint32_t>(std::max(CVarIdleSleep.Get(), 0));
    desc.m_frameLimit = static_cast<std::uint64_t>(std::max(CVarExitAfterFrames.Get(), 0));
    engine::ApplicationStatus failure = engine::ApplicationStatus::Failure;
    m_host = engine::ApplicationHost::Create(std::move(desc), m_counters, failure);
    if (!m_host)
    {
        return static_cast<SandboxExitCode>(failure);
    }
    rhi::Device& device = m_host->GetGraphics().GetDevice();
    m_capture = std::make_unique<engine::ImageCapture>(device);
    m_host->AddCapture(*m_capture);
    m_host->SetObserver(this);
    if (BenchmarkRun::IsRequested())
    {
        m_benchmark = std::make_unique<BenchmarkRun>(m_registry);
    }
    // Before the logs of the start, so that the console has them.
    rhi::WindowSystem& windows = m_host->GetGraphics().GetWindowSystem();
    m_tools = std::make_unique<SandboxTools>(m_registry, windows.GetInputSource(), windows.GetClipboard());
    m_input = std::make_unique<core::InputSystem>(m_tools->GetInputSource());
    m_scene = SandboxScene::Create(paths.GetAssetDirectory(), m_host->GetWorkers(), *m_input, m_benchmark != nullptr);
    if (m_benchmark && !m_scene)
    {
        REALITY_LOG(LogSandbox, Error, "The benchmark needs the cooked assets");
        return SandboxExitCode::Failure;
    }
    if (m_scene)
    {
        m_scene->RegisterCommands(m_tools->GetCommands());
    }

    StatusReport::LogCapabilities(device.GetCaps());
    StatusReport::LogSettings(m_registry);
    ControlsHelp::Log();
    // In the background: each asset is logged by the frame that finds it loaded. Without them the demo goes on.
    m_assets = m_benchmark ? nullptr : AssetShowcase::Create(paths.GetAssetDirectory(), m_host->GetWorkers());
    return SandboxExitCode::Success;
}

SandboxExitCode SandboxApplication::RunLoop()
{
    m_nextTitle = Clock::now();
    const engine::ApplicationStatus status = m_host->Run(*this);
    REALITY_LOG(LogSandbox, Info, "3D scene: {} frames with meshes and sky, the last with {} draws and {} triangles",
                m_host->GetSceneFrames(), m_stats.scene.draws, m_stats.scene.triangles);
    if (m_benchmark && !m_benchmark->WriteReport(m_host->GetGraphics().GetDevice().GetCaps()))
    {
        return SandboxExitCode::Failure;
    }
    if (CVarRequireScene.Get() && m_host->GetSceneFrames() == 0)
    {
        REALITY_LOG(LogSandbox, Error, "The 3D scene was never shown");
        return SandboxExitCode::Failure;
    }
    return static_cast<SandboxExitCode>(status);
}

bool SandboxApplication::Update(const engine::ApplicationFrame& frame, engine::FrameProxy& proxy)
{
    const Clock::time_point start = Clock::now();
    // The benchmark copies what it needs; the vector of the timings keeps its memory.
    m_stats = frame.m_stats;
    proxy.m_tag = 0;
    const bool isRunning = UpdateFrame(frame, proxy);
    if (isRunning && m_benchmark)
    {
        m_benchmark->GetRecorder().AddGameThread(
            m_benchmark->GetFrame(), std::chrono::duration<float, std::milli>(Clock::now() - start).count());
    }
    return isRunning;
}

void SandboxApplication::OnFrameDrawn(const engine::FrameReport& report)
{
    if (m_benchmark && report.m_tag != 0)
    {
        m_benchmark->GetRecorder().AddGpu(report.m_timedGraphNumber, report.m_stats.gpu);
        m_benchmark->GetRecorder().AddFrame(ReadTag(report.m_tag), report.m_graphNumber,
                                            report.m_stats.renderMilliseconds);
    }
}

engine::LoadProgress SandboxApplication::GetLoadProgress() const
{
    // The benchmark advances with every frame and has its own warm up.
    return m_scene && !m_benchmark ? m_scene->GetLoadProgress() : engine::LoadProgress{};
}

bool SandboxApplication::UpdateFrame(const engine::ApplicationFrame& frame, engine::FrameProxy& proxy)
{
    rhi::Window& window = m_host->GetGraphics().GetWindow();
    m_input->Update();

    const float elapsed = frame.m_elapsedSeconds;
    const float seconds = std::min(elapsed, std::max(CVarMaxTimeStep.Get(), 0.0f));

    const bool wasConsoleOpen = m_tools->IsConsoleOpen();
    m_tools->BeginFrame({window.GetSize(), window.GetFramebufferSize(), elapsed});

    if (frame.m_isCloseRequested || !ProcessInput(wasConsoleOpen, seconds))
    {
        // The frame of Dear ImGui is closed, although nothing draws it.
        m_tools->EndFrame(m_stats, elapsed, nullptr, std::nullopt, proxy.m_imgui);
        return false;
    }
    // After the console, so that what it changes is notified in this frame.
    m_registry.DispatchChanges();
    UpdateTitle();
    if (m_assets)
    {
        m_assets->Update();
    }

    proxy.m_sceneExtent = proxy.m_framebufferSize;
    std::optional<SelectionLabel> label;
    if (m_benchmark)
    {
        if (!UpdateBenchmark(frame, proxy))
        {
            m_tools->EndFrame(m_stats, elapsed, nullptr, std::nullopt, proxy.m_imgui);
            return false;
        }
    }
    else if (m_scene)
    {
        m_scene->Update(frame.m_now, seconds);
        m_scene->Extract(proxy.m_sceneExtent, proxy.m_scene);
        label = m_scene->GetSelection();
    }
    else
    {
        proxy.m_scene.Clear();
    }
    // After the extraction: the debug text uses the camera of this frame.
    m_tools->EndFrame(m_stats, elapsed, proxy.m_scene.camera ? &*proxy.m_scene.camera : nullptr, label,
                      proxy.m_imgui);
    return true;
}

bool SandboxApplication::UpdateBenchmark(const engine::ApplicationFrame& frame, engine::FrameProxy& proxy)
{
    if (!m_benchmark->Advance(frame.m_stats.scene))
    {
        return false;
    }
    proxy.m_sceneExtent = m_benchmark->GetExtent();
    proxy.m_tag = MakeTag(m_benchmark->GetFrame());
    m_scene->UpdateBenchmark(m_benchmark->GetTime(), m_benchmark->GetProgress());
    m_scene->Extract(proxy.m_sceneExtent, proxy.m_scene);
    return true;
}

bool SandboxApplication::ProcessInput(bool wasConsoleOpen, float seconds)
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

    rhi::Window& window = m_host->GetGraphics().GetWindow();
    SandboxCommands commands = SandboxController::Read(*m_input);
    if (wasConsoleOpen && m_input->WasKeyPressed(core::Key::Escape))
    {
        commands.quit = false;
    }
    if (commands.toggleStats)
    {
        ToggleStats();
    }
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
        if (commands.resetCamera)
        {
            m_scene->ResetCamera();
        }
        if (commands.selectNext)
        {
            m_scene->SelectNext();
        }
        if (commands.toggleNight)
        {
            SceneSettings::ToggleNight();
        }
        if (commands.toggleFlashlight)
        {
            SandboxFlashlight::Toggle();
        }
        const float turn = CVarSunSpeed.Get() * seconds;
        SceneSettings::MoveSun(commands.sunAzimuth * turn, commands.sunElevation * turn);
    }
    if (commands.cycleDebugView)
    {
        DebugViewControl::Cycle(m_registry);
    }
    if (commands.cycleShadowFilter)
    {
        ShadowFilterControl::Cycle(m_registry);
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

void SandboxApplication::ToggleStats()
{
    const core::ICVar* cvar = m_registry.Find(kStatsName);
    if (cvar == nullptr)
    {
        return;
    }
    const core::CVarValue value = cvar->GetValue();
    const bool* isVisible = std::get_if<bool>(&value);
    m_registry.Set(kStatsName, core::CVarValue{isVisible == nullptr || !*isVisible}, core::CVarLayer::Runtime);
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
    const rhi::DeviceCaps& caps = m_host->GetGraphics().GetDevice().GetCaps();
    std::string title =
        StatusReport::MakeSceneTitle(caps, m_stats.scene.draws, m_stats.scene.triangles,
                                     DebugViewControl::GetName(m_registry), GetVSync());
    if (title != m_title)
    {
        m_title = std::move(title);
        m_host->GetGraphics().GetWindow().SetTitle(m_title);
    }
}

} // namespace reality::sandbox
