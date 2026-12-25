#pragma once

#include <RealityEngine/Application/ApplicationHostDesc.h>
#include <RealityEngine/Application/ApplicationStatus.h>
#include <RealityEngine/Application/FrameProxy.h>
#include <RealityEngine/Stats/FrameStats.h>
#include <RealityRenderCore/RenderThread/ProxyBuffer.h>

#include <cstdint>
#include <memory>

namespace reality::core
{
class ThreadPool;
}

namespace reality::rendercore
{
class PipelineCacheSaver;
class RenderThread;
}

namespace reality::rhi
{
class PipelineCacheFile;
struct DeviceMessageCounters;
}

namespace reality::engine
{

class FramePresenter;
class FrameRenderer;
class GraphicsHost;
class IApplicationClient;
class IFrameCapture;
class IFrameObserver;

// The part that every application with a window has in common: the window, the device, the workers, the renderer, the Render
// Thread and the loop. The game, the editor and its Play mode run on the same one.
//
//   ApplicationStatus status = ApplicationStatus::Failure;
//   const auto host = ApplicationHost::Create(desc, counters, status);
//   if (!host) { return status; }
//   PlayerApplication client(*host, content);      // It uses GetGraphics and GetWorkers for what it needs.
//   return host->Run(client);
//
// Each frame of Run: RenderThread::BeginFrame, WindowSystem::PollEvents, IApplicationClient::Update and
// RenderThread::EndFrame with FrameRenderer. It also handles a lost surface, the pause while nothing can be presented, the
// limit of frames, when the window is shown and the file of the pipeline cache.
//
// Ownership: the main function, which destroys the client first. The counters must outlive it.
// Threads: the main thread, which is the Game Thread.
class ApplicationHost
{
public:
    // nullptr, with the reason logged; failure then has why.
    static std::unique_ptr<ApplicationHost> Create(ApplicationHostDesc desc, rhi::DeviceMessageCounters& counters,
                                                   ApplicationStatus& failure);
    ~ApplicationHost();

    ApplicationHost(const ApplicationHost&) = delete;
    ApplicationHost& operator=(const ApplicationHost&) = delete;

    GraphicsHost& GetGraphics() noexcept { return *m_graphics; }
    core::ThreadPool& GetWorkers() noexcept { return *m_workers; }

    // Before Run, which they must outlive.
    void AddCapture(IFrameCapture& capture);
    void SetObserver(IFrameObserver* observer) noexcept { m_observer = observer; }

    // Until the client or the limit of frames ends it. Once. When it returns, the Render Thread and the GPU are idle, the
    // captures have finished and no proxy has assets, so the client may be destroyed. Success, or Failure if the device was
    // lost or a frame could not be drawn.
    ApplicationStatus Run(IApplicationClient& client);

    std::uint64_t GetPresentedFrames() const noexcept; // 0 before Run.
    std::uint64_t GetSceneFrames() const noexcept; // Those with meshes and sky, for unattended runs.

private:
    explicit ApplicationHost(ApplicationHostDesc desc) noexcept;

    bool HandleRenderStatus(); // false to stop.

    ApplicationHostDesc m_desc;
    IFrameObserver* m_observer = nullptr;
    // Declaration order matters: they are destroyed in reverse order.
    std::unique_ptr<GraphicsHost> m_graphics;
    std::unique_ptr<core::ThreadPool> m_workers; // It runs tasks of the renderer.
    std::unique_ptr<rhi::PipelineCacheFile> m_pipelineCache; // Null without a folder.
    std::unique_ptr<FrameRenderer> m_renderer;
    std::unique_ptr<rendercore::PipelineCacheSaver> m_pipelineSaver; // Null without a cache.
    std::unique_ptr<FramePresenter> m_presenter; // By Run, with the observer.
    rendercore::ProxyBuffer<FrameProxy> m_proxies;
    FrameStats m_stats; // The last ones, for ApplicationFrame.
    bool m_isWindowShown = false;
    std::unique_ptr<rendercore::RenderThread> m_renderThread; // By Run. The last one: its thread uses the members above.
};

} // namespace reality::engine
