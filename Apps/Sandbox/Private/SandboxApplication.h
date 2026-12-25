#pragma once

#include "SandboxExitCode.h"

#include <RealityEngine/Application/IApplicationClient.h>
#include <RealityEngine/Application/IFrameObserver.h>
#include <RealityEngine/Stats/FrameStats.h>

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>

namespace reality::core
{
class CVarRegistry;
class InputSystem;
} // namespace reality::core

namespace reality::engine
{
class ApplicationHost;
class ImageCapture;
}

namespace reality::rhi
{
struct DeviceMessageCounters;
}

namespace reality::sandbox
{

class AssetShowcase;
class BenchmarkRun;
class SandboxPaths;
class SandboxScene;
class SandboxTools;

// The demo, on an engine::ApplicationHost. It reads the input and copies what it decides into the proxy of the frame. The
// tools of SandboxTools see the input first.
// With sys.Sandbox.Benchmark it measures the reference scene instead, and quits: see BenchmarkRun.
//
// CVars:
// - sys.Sandbox.RequireScene: fails if no frame showed the 3D scene, for unattended runs.
// - sys.Sandbox.ExitAfterFrames: quits after that many frames, for unattended runs. 0: never.
// - sys.Sandbox.IdleSleep: milliseconds of pause of a frame that cannot be presented.
// - sys.Sandbox.MaxTimeStep: seconds; longer frames, such as while the window is dragged, count as this.
// - sys.Sandbox.TitleInterval: seconds between updates of the title.
// - sys.Sandbox.Window.Width, .Height (screen coordinates) and .Fullscreen. StartupOnly.
//
// Threads: main thread, except OnFrameDrawn, which is of the Render Thread.
class SandboxApplication final : private engine::IApplicationClient, private engine::IFrameObserver
{
public:
    SandboxApplication(core::CVarRegistry& registry, rhi::DeviceMessageCounters& counters) noexcept;
    ~SandboxApplication();

    SandboxApplication(const SandboxApplication&) = delete;
    SandboxApplication& operator=(const SandboxApplication&) = delete;

    // Runs until the user quits.
    SandboxExitCode Run(const SandboxPaths& paths);

private:
    using Clock = std::chrono::steady_clock;

    bool Update(const engine::ApplicationFrame& frame, engine::FrameProxy& proxy) override;
    engine::LoadProgress GetLoadProgress() const override;
    void OnFrameDrawn(const engine::FrameReport& report) override;
    SandboxExitCode Initialize(const SandboxPaths& paths);
    SandboxExitCode RunLoop();
    // Instead of what UpdateFrame does with the scene.
    bool UpdateBenchmark(const engine::ApplicationFrame& frame, engine::FrameProxy& proxy);
    // The input and the proxy of the frame. false to quit.
    bool UpdateFrame(const engine::ApplicationFrame& frame, engine::FrameProxy& proxy);
    // wasConsoleOpen: at the start of the frame, so that the Escape that closes it does not quit too. seconds: of the
    // frame, for what moves while a key is down.
    bool ProcessInput(bool wasConsoleOpen, float seconds);
    void CycleVSync();
    void ToggleStats();
    void UpdateTitle();
    std::int32_t GetVSync() const;

    core::CVarRegistry& m_registry;
    rhi::DeviceMessageCounters& m_counters;
    // Declaration order matters: they are destroyed in reverse order.
    std::unique_ptr<engine::ApplicationHost> m_host; // The workers, the device and the renderer: everything below uses them.
    std::unique_ptr<engine::ImageCapture> m_capture; // sys.Capture.File.
    // Null if there are no cooked assets. It loads on the workers, so it is destroyed before them.
    std::unique_ptr<AssetShowcase> m_assets;
    std::unique_ptr<BenchmarkRun> m_benchmark; // Null unless it was asked for.
    // Its source filters the input, so it is destroyed after the InputSystem.
    std::unique_ptr<SandboxTools> m_tools;
    std::unique_ptr<core::InputSystem> m_input;
    // Null if there are no cooked assets. It uses the input and the workers.
    std::unique_ptr<SandboxScene> m_scene;
    engine::FrameStats m_stats; // The last ones of the Render Thread.
    Clock::time_point m_nextTitle;
    std::string m_title;
};

} // namespace reality::sandbox
