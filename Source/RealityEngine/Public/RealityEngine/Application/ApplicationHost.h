#pragma once

#include <RealityEngine/Application/ApplicationHostDesc.h>
#include <RealityEngine/Application/ApplicationStatus.h>
#include <RealityEngine/Application/FrameProxy.h>
#include <RealityEngine/Application/OffscreenImageExchange.h>
#include <RealityEngine/Stats/FrameStats.h>
#include <RealityRenderCore/RenderThread/ProxyBuffer.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace reality::core
{
class ThreadPool;
struct GeneratedMaterialShader;
struct MaterialProgramRef;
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
// Run starts by waiting for the pipelines, see PipelineStartup, while the window answers and, if it takes long, shows the
// startup screen. Closing the window then ends the program with Success, before the client is updated at all.
//
// While IApplicationClient::GetLoadProgress has something pending from the start, the frames of Run are loading frames:
// the client is updated with the time stopped, what it gives is applied and drawn out of sight, and the startup screen
// stays, or appears after r.Pipelines.ScreenDelay, with its bar going on. They do not count for the frame limit, the
// captures nor the observer. They end when nothing is pending, nor any pipeline in the Precompile mode, for
// sys.Loading.SettleFrames frames, or after sys.Loading.TimeoutSeconds. The first frame that is shown is complete.
//
// CVars sys.Loading.MaxFrameMilliseconds and .CheckedFrames: Run ends with Failure if one of the first CheckedFrames
// frames presented after loading takes longer than that. 0, the default: it is only logged.
//
// Each frame of Run: RenderThread::BeginFrame, WindowSystem::PollEvents, IApplicationClient::Update and
// RenderThread::EndFrame with FrameRenderer. It also handles a lost surface, the pause while nothing can be presented, the
// limit of frames, when the window is shown and the file of the pipeline cache, which it also saves while running. Once
// started, the Game Thread updates and the Render Thread draws under a rhi::PipelineCreationBan.
//
// CVar r.Pipelines.RecordFile, DevelopmentOnly and without effect in Shipping: a text file, core::MaterialProgramList, to
// which closing adds the programs that the pipeline set did not have. Empty by default.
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
    OffscreenImageExchange& GetOffscreenImages() noexcept { return m_offscreenImages; } // Of FrameProxy::m_offscreen.

    // Before Run, which they must outlive.
    void AddCapture(IFrameCapture& capture);
    void SetObserver(IFrameObserver* observer) noexcept { m_observer = observer; }

    // Requests the programs of a pipeline set before materials need them. Before Run it is part of what the start waits
    // for; during Run, such as from IApplicationClient::Update, they are compiled in the background. A missing or damaged
    // file is logged and the game goes on: its programs are found out as materials load. The shaders of the material graphs
    // that it names are read from the .rmat of the folder of the file, which blocks: see GeneratedShaderLoader.
    void PrewarmPipelines(const std::filesystem::path& listFile);

    // Until the client or the limit of frames ends it. Once. When it returns, the Render Thread and the GPU are idle, the
    // captures have finished and no proxy has assets, so the client may be destroyed. Success, or Failure if the device was
    // lost or a frame could not be drawn.
    ApplicationStatus Run(IApplicationClient& client);

    std::uint64_t GetPresentedFrames() const noexcept; // 0 before Run.
    std::uint64_t GetSceneFrames() const noexcept; // Those with meshes and sky, for unattended runs.

private:
    explicit ApplicationHost(ApplicationHostDesc desc) noexcept;

    bool HandleRenderStatus(); // false to stop.
    // Into m_pendingShaders, those of the graphs that the programs name.
    void LoadGeneratedShaders(std::span<const core::MaterialProgramRef> programs,
                              const std::filesystem::path& cookedDirectory);
    void ApplyPendingPrograms(); // With the Render Thread idle, or without it.
    // Draws the startup screen until the game may start. Nothing to go on, otherwise how Run ends.
    std::optional<ApplicationStatus> RunStartup();
    void Close(); // Saves the cache and the recording.
    double GetStartSeconds() const; // Since RunStartup.

    ApplicationHostDesc m_desc;
    IFrameObserver* m_observer = nullptr;
    // Declaration order matters: they are destroyed in reverse order.
    std::unique_ptr<GraphicsHost> m_graphics;
    std::unique_ptr<core::ThreadPool> m_workers; // It runs tasks of the renderer.
    std::unique_ptr<rhi::PipelineCacheFile> m_pipelineCache; // Null without a folder.
    OffscreenImageExchange m_offscreenImages;
    std::unique_ptr<FrameRenderer> m_renderer;
    std::unique_ptr<rendercore::PipelineCacheSaver> m_pipelineSaver; // Null without a cache.
    std::unique_ptr<FramePresenter> m_presenter; // By Run, with the observer.
    rendercore::ProxyBuffer<FrameProxy> m_proxies;
    FrameStats m_stats; // The last ones, for ApplicationFrame.
    std::vector<core::MaterialProgramRef> m_pendingPrograms; // Of PrewarmPipelines, still to be requested.
    std::vector<core::GeneratedMaterialShader> m_pendingShaders; // The generated ones that they name.
    bool m_hasPendingPrograms = false; // Also an empty set counts: from then on a program can be unforeseen.
    bool m_isLoadConfirmed = false;
    bool m_isWindowShown = false;
    bool m_isLoadingAhead = false; // The client has something to load after the pipelines.
    float m_startupFraction = 0.0f; // Of the bar of the startup screen, which never goes back.
    std::chrono::steady_clock::time_point m_startTime{}; // Of RunStartup.
    std::unique_ptr<rendercore::RenderThread> m_renderThread; // By Run. The last one: its thread uses the members above.
};

} // namespace reality::engine
