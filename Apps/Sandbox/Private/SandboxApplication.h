#pragma once

#include "SandboxExitCode.h"
#include "SandboxProxy.h"

#include <RealityRenderCore/RenderThread/ProxyBuffer.h>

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

namespace reality::rendercore
{
class RenderThread;
}

namespace reality::rhi
{
class PipelineCacheFile;
struct DeviceMessageCounters;
}

namespace reality::sandbox
{

class AssetShowcase;
class BenchmarkRun;
class GraphicsContext;
class SandboxFrameRenderer;
class SandboxPaths;
class SandboxRenderer;
class SandboxScene;
class SandboxTools;

// The demo: initialization and frame loop. The main thread is the Game Thread: it reads the input and copies
// what it decides into a proxy; a RenderThread draws it. The tools of SandboxTools see the input first.
// With sys.Sandbox.Benchmark it measures the reference scene instead, and quits: see BenchmarkRun.
//
// CVars:
// - sys.Sandbox.RequireScene: fails if no frame showed the 3D scene, for unattended runs.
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
    // Instead of what UpdateFrame does with the scene.
    bool UpdateBenchmark(SandboxProxy& proxy);
    // Acts on what the Render Thread says of its last frame. false to stop, with the reason in m_exitCode.
    bool HandleRenderStatus();
    // Between BeginFrame and EndFrame: the input and the proxy of the frame. false to quit.
    bool UpdateFrame(const rendercore::RenderFrame& frame);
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
    std::unique_ptr<GraphicsContext> m_graphics;
    // It runs tasks of the renderer, so it must outlive it.
    std::unique_ptr<core::ThreadPool> m_workers;
    // Null if there are no cooked assets. It loads on the workers, so it is destroyed before them.
    std::unique_ptr<AssetShowcase> m_assets;
    // Null if the user has no data folder. Saved after the start and when closing.
    std::unique_ptr<rhi::PipelineCacheFile> m_pipelineCache;
    std::unique_ptr<SandboxRenderer> m_renderer;
    std::unique_ptr<BenchmarkRun> m_benchmark; // Null unless it was asked for.
    std::unique_ptr<SandboxFrameRenderer> m_frameRenderer;
    // Its source filters the input, so it is destroyed after the InputSystem.
    std::unique_ptr<SandboxTools> m_tools;
    std::unique_ptr<core::InputSystem> m_input;
    // Null if there are no cooked assets. It uses the input and the workers.
    std::unique_ptr<SandboxScene> m_scene;
    // After the scene: its handles are released before the loader is destroyed.
    rendercore::ProxyBuffer<SandboxProxy> m_proxies;
    SandboxExitCode m_exitCode = SandboxExitCode::Success;
    Clock::time_point m_previousFrame;
    Clock::time_point m_nextTitle;
    std::string m_title;
    // The last one: it is destroyed first, and its thread uses the members above.
    std::unique_ptr<rendercore::RenderThread> m_renderThread;
};

} // namespace reality::sandbox
