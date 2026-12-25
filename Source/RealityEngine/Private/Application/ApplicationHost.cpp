#include <RealityEngine/Application/ApplicationHost.h>

#include "Application/FramePresenter.h"
#include "Application/PipelineProgramFiles.h"
#include "Scene/SceneLog.h"

#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/LooseAssetSource.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Material/GeneratedMaterialShader.h>
#include <RealityCore/Material/MaterialProgramRef.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEngine/Application/ApplicationFrame.h>
#include <RealityEngine/Application/FrameRenderer.h>
#include <RealityEngine/Application/GraphicsHost.h>
#include <RealityEngine/Application/IApplicationClient.h>
#include <RealityEngine/Application/PipelineStartup.h>
#include <RealityEngine/Application/StartupPhase.h>
#include <RealityEngine/RenderBridge/GeneratedShaderLoader.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/PipelineCacheFile.h>
#include <RealityRHI/Device/PipelineCreationBan.h>
#include <RealityRHI/Device/PipelineCreationMonitor.h>
#include <RealityRHI/Platform/Window.h>
#include <RealityRHI/Platform/WindowSystem.h>
#include <RealityRHI/Swapchain/Swapchain.h>
#include <RealityRenderCore/RenderThread/RenderThread.h>
#include <RealityRenderCore/Shaders/PipelineCacheSaver.h>
#include <RealityRenderCore/Shaders/PipelineKey.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>

#include <algorithm>
#include <chrono>
#include <iterator>
#include <string>
#include <thread>
#include <utility>

namespace reality::engine
{
namespace
{

core::CVar<std::int32_t> CVarSettleFrames(
    "sys.Loading.SettleFrames", 4,
    "Frames drawn out of sight with everything loaded before the first one is shown, for what takes several frames.");
core::CVar<float> CVarTimeout("sys.Loading.TimeoutSeconds", 60.0f,
                              "Seconds after which the game is shown although something is still loading.");
core::CVar<float> CVarMaxFrame("sys.Loading.MaxFrameMilliseconds", 0.0f,
                               "Fails if one of the first frames after loading takes longer than this. 0: never.");
core::CVar<std::int32_t> CVarCheckedFrames("sys.Loading.CheckedFrames", 60,
                                           "Frames after loading that sys.Loading.MaxFrameMilliseconds checks.");

} // namespace

ApplicationHost::ApplicationHost(ApplicationHostDesc desc) noexcept
    : m_desc(std::move(desc))
{
}

ApplicationHost::~ApplicationHost() = default;

std::unique_ptr<ApplicationHost> ApplicationHost::Create(ApplicationHostDesc desc,
                                                         rhi::DeviceMessageCounters& counters,
                                                         ApplicationStatus& failure)
{
    std::unique_ptr<ApplicationHost> host(new ApplicationHost(std::move(desc)));
    host->m_graphics = GraphicsHost::Create(host->m_desc.m_window, counters, failure);
    if (!host->m_graphics)
    {
        return nullptr;
    }
    rhi::Device& device = host->m_graphics->GetDevice();
    // Before any pipeline is created.
    if (!host->m_desc.m_pipelineCacheDirectory.empty())
    {
        host->m_pipelineCache =
            std::make_unique<rhi::PipelineCacheFile>(device, host->m_desc.m_pipelineCacheDirectory);
        host->m_pipelineCache->Load();
    }
    host->m_workers = std::make_unique<core::ThreadPool>(core::ThreadPool::GetDefaultWorkerCount());
    host->m_renderer =
        FrameRenderer::Create(device, host->m_graphics->GetSwapchain().GetFormat(), host->m_desc.m_shaderDirectory,
                              *host->m_workers, host->m_desc.m_hasImGui, host->m_offscreenImages,
                              host->m_pipelineCache ? host->m_pipelineCache->GetKeys(rendercore::PipelineKey::kVersion)
                                                    : std::span<const std::uint64_t>());
    if (!host->m_renderer)
    {
        failure = ApplicationStatus::Failure;
        return nullptr;
    }
    if (host->m_pipelineCache)
    {
        host->m_pipelineSaver = std::make_unique<rendercore::PipelineCacheSaver>(
            *host->m_pipelineCache, host->m_renderer->GetPipelines(), *host->m_workers);
    }
    if (!host->m_desc.m_pipelineListFile.empty())
    {
        host->PrewarmPipelines(host->m_desc.m_pipelineListFile);
    }
    return host;
}

void ApplicationHost::PrewarmPipelines(const std::filesystem::path& listFile)
{
    std::vector<core::MaterialProgramRef> programs = PipelineProgramFiles::ReadSet(listFile);
    LoadGeneratedShaders(programs, listFile.parent_path());
    m_pendingPrograms.insert(m_pendingPrograms.end(), std::make_move_iterator(programs.begin()),
                             std::make_move_iterator(programs.end()));
    m_hasPendingPrograms = true;
}

void ApplicationHost::LoadGeneratedShaders(std::span<const core::MaterialProgramRef> programs,
                                           const std::filesystem::path& cookedDirectory)
{
    const auto isGenerated = [](const core::MaterialProgramRef& program) {
        return core::GeneratedMaterialShader::IsGeneratedName(program.m_shader);
    };
    if (std::ranges::none_of(programs, isGenerated))
    {
        return; // Without graphs there is no need of the manifest.
    }
    core::AssetLoadError error = core::AssetLoadError::None;
    const auto source = core::LooseAssetSource::Open(cookedDirectory, error);
    if (!source)
    {
        return; // Logged by Open. Their pipelines are compiled when their materials load.
    }
    core::AssetLoader loader(*source, *m_workers);
    std::vector<std::string> warnings;
    std::vector<core::GeneratedMaterialShader> shaders =
        GeneratedShaderLoader::Load(loader, programs, m_renderer->GetMaterialShaders(), warnings);
    for (const std::string& warning : warnings)
    {
        REALITY_LOG(LogScene, Warning, "{}", warning);
    }
    m_pendingShaders.insert(m_pendingShaders.end(), std::make_move_iterator(shaders.begin()),
                            std::make_move_iterator(shaders.end()));
}

void ApplicationHost::ApplyPendingPrograms()
{
    if (m_hasPendingPrograms)
    {
        m_renderer->Prewarm(m_pendingPrograms, m_pendingShaders);
        m_pendingPrograms.clear();
        m_pendingShaders.clear();
        m_hasPendingPrograms = false;
    }
}

std::optional<ApplicationStatus> ApplicationHost::RunStartup()
{
    using Clock = std::chrono::steady_clock;
    rendercore::PipelineLibrary& pipelines = m_renderer->GetPipelines();
    PipelineStartup startup(PipelineStartup::IsPrecompileMode());
    m_startTime = Clock::now();
    const auto elapsed = [this] { return GetStartSeconds(); };
    bool wasScreenShown = false;
    for (;;)
    {
        rhi::Window& window = m_graphics->GetWindow();
        for (const rhi::WindowEvent& event : m_graphics->GetWindowSystem().PollEvents())
        {
            if (event.window == window.GetId() && event.type == rhi::WindowEventType::CloseRequested)
            {
                REALITY_LOG(LogScene, Info, "Closed while preparing the pipelines");
                return ApplicationStatus::Success;
            }
        }
        pipelines.Update();
        if (startup.Update(pipelines.GetProgress(), elapsed()) == StartupPhase::Done)
        {
            break;
        }
        if (!startup.IsScreenVisible())
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            continue;
        }
        // With something to load afterwards, the pipelines are the first half of the bar.
        m_startupFraction = std::max(m_startupFraction, startup.GetFraction() * (m_isLoadingAhead ? 0.5f : 1.0f));
        static_cast<void>(m_presenter->RenderStartup(window.GetFramebufferSize(), m_startupFraction));
        if (!HandleRenderStatus())
        {
            return ApplicationStatus::Failure;
        }
        if (!m_isWindowShown)
        {
            window.Show();
            m_isWindowShown = true;
        }
        wasScreenShown = true;
        // The workers need the processor more than the bar.
        std::this_thread::sleep_for(std::chrono::milliseconds(m_desc.m_idleMilliseconds));
    }
    if (!m_renderer->FinishCreation())
    {
        return ApplicationStatus::Failure;
    }
    const rendercore::PipelineProgress progress = pipelines.GetProgress();
    REALITY_LOG(LogScene, Info,
                "Start: waited {} ms for the pipelines, {} compiled and {} from the cache, {} still pending; the startup "
                "screen was {}",
                static_cast<std::int64_t>(elapsed() * 1000.0), progress.compiled, progress.known,
                pipelines.GetStats().pendingCount, wasScreenShown ? "shown" : "not shown");
    // Already now, so that a crash does not lose what was compiled. A failure is logged and changes nothing.
    if (m_pipelineSaver)
    {
        m_pipelineSaver->SaveNow();
    }
    return std::nullopt;
}

double ApplicationHost::GetStartSeconds() const
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - m_startTime).count();
}

void ApplicationHost::Close()
{
    if (m_pipelineSaver)
    {
        m_pipelineSaver->SaveNow();
        // Closing properly is not a crash, even before the first frame.
        m_pipelineCache->ConfirmLoad();
    }
    PipelineProgramFiles::Record(m_renderer->GetUnforeseenPrograms());
    const rendercore::PipelineProgress progress = m_renderer->GetPipelines().GetProgress();
    const rhi::PipelineCreationStats created = rhi::PipelineCreationMonitor::GetStats();
    REALITY_LOG(LogScene, Info,
                "Pipelines: {} compiled and {} from the cache, {} still pending; {} created by the driver, {} in a frame",
                progress.compiled, progress.known, m_renderer->GetPipelines().GetStats().pendingCount, created.created,
                created.banned);
}

void ApplicationHost::AddCapture(IFrameCapture& capture)
{
    m_renderer->AddCapture(capture);
}

std::uint64_t ApplicationHost::GetPresentedFrames() const noexcept
{
    return m_presenter ? m_presenter->GetPresentedFrames() : 0;
}

std::uint64_t ApplicationHost::GetSceneFrames() const noexcept
{
    return m_presenter ? m_presenter->GetSceneFrames() : 0;
}

bool ApplicationHost::HandleRenderStatus()
{
    switch (m_presenter->GetStatus())
    {
    case rhi::SwapchainStatus::Ready:
        return true;
    case rhi::SwapchainStatus::Unavailable:
        std::this_thread::sleep_for(std::chrono::milliseconds(m_desc.m_idleMilliseconds));
        return true;
    case rhi::SwapchainStatus::SurfaceLost:
        // The swapchain is created and destroyed on the main thread, with the Render Thread idle.
        if (m_renderThread)
        {
            m_renderThread->Flush();
        }
        m_renderer->ReleaseFramebuffers();
        if (m_graphics->RecreateSwapchain())
        {
            m_presenter->ResetStatus();
            return true;
        }
        break;
    case rhi::SwapchainStatus::DeviceLost:
        break;
    }
    return false;
}

ApplicationStatus ApplicationHost::Run(IApplicationClient& client)
{
    m_presenter = std::make_unique<FramePresenter>(*m_graphics, *m_renderer, m_observer);
    ApplyPendingPrograms();
    bool isLoading = client.GetLoadProgress().m_pending != 0;
    m_isLoadingAhead = isLoading;
    if (const std::optional<ApplicationStatus> ended = RunStartup())
    {
        Close();
        return *ended;
    }
    m_presenter->ResetStatus();
    m_renderer->GetPipelines().SetPlaying(true);
    // From here on, what submits to the device belongs to its thread.
    m_renderThread = std::make_unique<rendercore::RenderThread>();

    using Clock = std::chrono::steady_clock;
    Clock::time_point previous = Clock::now();
    std::uint64_t count = 0;
    ApplicationStatus result = ApplicationStatus::Success;
    bool isRunning = true;
    // While loading, the time of the client stands still; afterwards it goes on from there.
    const Clock::time_point loadingStart = previous;
    Clock::duration loadingTime = Clock::duration::zero();
    const float loadingBase = m_startupFraction;
    std::int32_t settledFrames = 0;
    std::uint64_t loadingFrames = 0;
    bool wasLoading = isLoading;
    float gameMilliseconds = 0.0f; // Of the previous frame.
    while (isRunning)
    {
        if (!HandleRenderStatus())
        {
            result = ApplicationStatus::Failure;
            break;
        }
        // Waits for the Render Thread: the input is read after it, for lower latency.
        const rendercore::RenderFrame frame = m_renderThread->BeginFrame();
        const Clock::time_point gameStart = Clock::now();
        rhi::Window& window = m_graphics->GetWindow();
        const auto events = m_graphics->GetWindowSystem().PollEvents();
        bool isCloseRequested = false;
        for (const rhi::WindowEvent& event : events)
        {
            isCloseRequested |=
                event.window == window.GetId() && event.type == rhi::WindowEventType::CloseRequested;
        }
        const Clock::time_point now = Clock::now();
        const float elapsed = isLoading ? 0.0f : std::chrono::duration<float>(now - previous).count();
        previous = now;
        m_presenter->GetStats().Read(m_stats);

        FrameProxy& proxy = m_proxies.Write(frame);
        proxy.m_framebufferSize = window.GetFramebufferSize();
        {
            const rhi::PipelineCreationBan ban;
            isRunning = client.Update({.m_number = count + 1,
                                       .m_now = isLoading ? loadingStart : now - loadingTime,
                                       .m_elapsedSeconds = elapsed,
                                       .m_gameMilliseconds = gameMilliseconds,
                                       .m_events = events,
                                       .m_isCloseRequested = isCloseRequested,
                                       .m_stats = m_stats},
                                      proxy);
        }
        const bool isScreenVisible = m_isWindowShown || GetStartSeconds() >= PipelineStartup::GetScreenDelay();
        LoadProgress progress;
        if (isLoading && isRunning)
        {
            progress = client.GetLoadProgress();
            const float done = progress.m_total != 0
                ? 1.0f - static_cast<float>(progress.m_pending) / static_cast<float>(progress.m_total)
                : 0.0f;
            m_startupFraction = std::max(m_startupFraction, loadingBase + (1.0f - loadingBase) * done);
            m_renderThread->EndFrame([this, frame, fraction = m_startupFraction] {
                const rhi::PipelineCreationBan ban;
                m_presenter->RenderLoading(m_proxies.Read(frame), fraction);
            });
        }
        else if (isRunning)
        {
            m_renderThread->EndFrame([this, frame] {
                {
                    const rhi::PipelineCreationBan ban;
                    m_presenter->Render(m_proxies.Read(frame));
                }
                if (m_pipelineSaver)
                {
                    m_pipelineSaver->Update();
                }
            });
        }
        else
        {
            m_renderThread->EndFrame([] {});
        }
        gameMilliseconds = std::chrono::duration<float, std::milli>(Clock::now() - gameStart).count();
        // Asked for during the frame: rare, so it may wait for the Render Thread.
        if (m_hasPendingPrograms)
        {
            m_renderThread->Flush();
            ApplyPendingPrograms();
        }
        // Once there is something to see in it.
        if (!m_isWindowShown && (isLoading ? isScreenVisible : m_presenter->GetPresentedFrames() > 1))
        {
            window.Show();
            m_isWindowShown = true;
        }
        // It drew with what was loaded.
        if (!m_isLoadConfirmed && m_pipelineCache && m_presenter->GetPresentedFrames() > 0)
        {
            m_pipelineCache->ConfirmLoad();
            m_isLoadConfirmed = true;
        }
        if (!isLoading)
        {
            ++count;
            isRunning = isRunning && (m_desc.m_frameLimit == 0 || count < m_desc.m_frameLimit);
            continue;
        }
        ++loadingFrames;
        const bool isCompiling =
            PipelineStartup::IsPrecompileMode() && m_presenter->GetPendingPipelines() != 0;
        settledFrames = progress.m_pending == 0 && !isCompiling ? settledFrames + 1 : 0;
        const bool isTooLong = GetStartSeconds() >= static_cast<double>(CVarTimeout.Get());
        if (isRunning && (settledFrames >= std::max(CVarSettleFrames.Get(), 1) || isTooLong))
        {
            m_renderThread->Flush();
            m_renderer->ReleaseStartup();
            const Clock::time_point end = Clock::now();
            loadingTime = end - loadingStart;
            previous = end;
            isLoading = false;
            m_presenter->CheckFrames(static_cast<std::uint32_t>(std::max(CVarCheckedFrames.Get(), 0)));
            if (isTooLong)
            {
                REALITY_LOG(LogScene, Warning, "Still loading after {} seconds: the game is shown as it is",
                            CVarTimeout.Get());
            }
            REALITY_LOG(LogScene, Info,
                        "Load: ready {} ms after the start, with {} assets and {} loading frames; the startup screen was "
                        "{}",
                        static_cast<std::int64_t>(GetStartSeconds() * 1000.0), progress.m_total, loadingFrames,
                        m_isWindowShown ? "shown" : "not shown");
        }
        else
        {
            // The workers need the processor.
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    m_renderThread->Flush();
    // The last frames may have failed after the last check.
    if (m_presenter->GetStatus() == rhi::SwapchainStatus::DeviceLost)
    {
        result = ApplicationStatus::Failure;
    }
    m_graphics->GetDevice().WaitIdle();
    // The Render Thread is idle and runs nothing else.
    m_renderer->FinishCaptures();
    m_renderer->ReleaseStartup(); // If it was closed while loading.
    // Releases the assets of every proxy: each slot is written once more, without drawing.
    for (std::uint32_t slot = 0; slot < rendercore::RenderFrame::kMaxSlots; ++slot)
    {
        const rendercore::RenderFrame frame = m_renderThread->BeginFrame();
        m_proxies.Write(frame).Clear();
        m_renderThread->EndFrame([] {});
    }
    m_renderThread->Flush();
    Close();
    m_presenter->LogFrameTimes();
    if (wasLoading && !isLoading)
    {
        const double worst = m_presenter->GetWorstCheckedFrame();
        const auto limit = static_cast<double>(CVarMaxFrame.Get());
        REALITY_LOG(LogScene, Info, "Load: the worst of the first {} frames after loading took {:.2f} ms",
                    CVarCheckedFrames.Get(), worst);
        if (limit > 0.0 && worst > limit)
        {
            REALITY_LOG(LogScene, Error, "Load: a frame took more than sys.Loading.MaxFrameMilliseconds, {:.2f}", limit);
            result = ApplicationStatus::Failure;
        }
    }
    REALITY_LOG(LogScene, Info, "Closing after {} frames, {} presented", count, GetPresentedFrames());
    return result;
}

} // namespace reality::engine
