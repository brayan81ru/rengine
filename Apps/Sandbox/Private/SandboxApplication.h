#pragma once

#include "SandboxExitCode.h"

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>

namespace reality::core
{
class CVarRegistry;
class InputSystem;
class ThreadPool;
} // namespace reality::core

namespace reality::rhi
{
class PipelineCacheFile;
struct DeviceMessageCounters;
}

namespace reality::sandbox
{

class GraphicsContext;
class SandboxController;
class SandboxPaths;
class SandboxRenderer;

// The demo: initialization and frame loop.
//
// CVars:
// - sys.Sandbox.ExitAfterFrames: quits after that many frames, for unattended runs. 0: never.
// - sys.Sandbox.IdleSleep: milliseconds of pause of a frame that cannot be presented.
// - sys.Sandbox.MaxTimeStep: seconds; longer frames, such as while the window is dragged, count as this.
// - sys.Sandbox.TitleInterval: seconds between updates of the title.
//
// Threads: main thread.
class SandboxApplication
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

    SandboxExitCode Initialize(const SandboxPaths& paths);
    SandboxExitCode RunLoop();
    // One frame between FramesInFlight::Begin and End. false to stop, with the reason in m_exitCode.
    bool RunFrame();
    bool ProcessInput(float seconds);
    bool Render();
    void CycleVSync();
    void UpdateTitle();
    std::int32_t GetVSync() const;

    core::CVarRegistry& m_registry;
    rhi::DeviceMessageCounters& m_counters;
    // Declaration order matters: they are destroyed in reverse order.
    std::unique_ptr<GraphicsContext> m_graphics;
    // It runs tasks of the renderer, so it must outlive it.
    std::unique_ptr<core::ThreadPool> m_workers;
    // Null if the user has no data folder. Saved after the start and when closing.
    std::unique_ptr<rhi::PipelineCacheFile> m_pipelineCache;
    std::unique_ptr<SandboxRenderer> m_renderer;
    std::unique_ptr<core::InputSystem> m_input;
    std::unique_ptr<SandboxController> m_controller;
    SandboxExitCode m_exitCode = SandboxExitCode::Success;
    Clock::time_point m_previousFrame;
    Clock::time_point m_nextTitle;
    std::string m_title;
    std::uint64_t m_presentedFrames = 0;
};

} // namespace reality::sandbox
