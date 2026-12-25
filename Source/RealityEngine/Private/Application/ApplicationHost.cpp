#include <RealityEngine/Application/ApplicationHost.h>

#include "Application/FramePresenter.h"
#include "Application/PipelineProgramFiles.h"
#include "Scene/SceneLog.h"

#include <RealityCore/Log/Log.h>
#include <RealityCore/Material/MaterialProgramRef.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEngine/Application/ApplicationFrame.h>
#include <RealityEngine/Application/FrameRenderer.h>
#include <RealityEngine/Application/GraphicsHost.h>
#include <RealityEngine/Application/IApplicationClient.h>
#include <RealityEngine/Application/PipelineStartup.h>
#include <RealityEngine/Application/StartupPhase.h>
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

#include <chrono>
#include <iterator>
#include <thread>
#include <utility>

namespace reality::engine
{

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
                              *host->m_workers, host->m_desc.m_hasImGui,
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
    m_pendingPrograms.insert(m_pendingPrograms.end(), std::make_move_iterator(programs.begin()),
                             std::make_move_iterator(programs.end()));
    m_hasPendingPrograms = true;
}

void ApplicationHost::ApplyPendingPrograms()
{
    if (m_hasPendingPrograms)
    {
        m_renderer->Prewarm(m_pendingPrograms);
        m_pendingPrograms.clear();
        m_hasPendingPrograms = false;
    }
}

std::optional<ApplicationStatus> ApplicationHost::RunStartup()
{
    using Clock = std::chrono::steady_clock;
    rendercore::PipelineLibrary& pipelines = m_renderer->GetPipelines();
    PipelineStartup startup(PipelineStartup::IsPrecompileMode());
    const Clock::time_point start = Clock::now();
    const auto elapsed = [start] { return std::chrono::duration<double>(Clock::now() - start).count(); };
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
        static_cast<void>(m_presenter->RenderStartup(window.GetFramebufferSize(), startup.GetFraction()));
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
    while (isRunning)
    {
        if (!HandleRenderStatus())
        {
            result = ApplicationStatus::Failure;
            break;
        }
        // Waits for the Render Thread: the input is read after it, for lower latency.
        const rendercore::RenderFrame frame = m_renderThread->BeginFrame();
        rhi::Window& window = m_graphics->GetWindow();
        const auto events = m_graphics->GetWindowSystem().PollEvents();
        bool isCloseRequested = false;
        for (const rhi::WindowEvent& event : events)
        {
            isCloseRequested |=
                event.window == window.GetId() && event.type == rhi::WindowEventType::CloseRequested;
        }
        const Clock::time_point now = Clock::now();
        const float elapsed = std::chrono::duration<float>(now - previous).count();
        previous = now;
        m_presenter->GetStats().Read(m_stats);

        FrameProxy& proxy = m_proxies.Write(frame);
        proxy.m_framebufferSize = window.GetFramebufferSize();
        {
            const rhi::PipelineCreationBan ban;
            isRunning = client.Update({.m_number = count + 1,
                                       .m_now = now,
                                       .m_elapsedSeconds = elapsed,
                                       .m_events = events,
                                       .m_isCloseRequested = isCloseRequested,
                                       .m_stats = m_stats},
                                      proxy);
        }
        if (isRunning)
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
        // Asked for during the frame: rare, so it may wait for the Render Thread.
        if (m_hasPendingPrograms)
        {
            m_renderThread->Flush();
            ApplyPendingPrograms();
        }
        // Once there is something to see in it.
        if (!m_isWindowShown && m_presenter->GetPresentedFrames() > 1)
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
        ++count;
        isRunning = isRunning && (m_desc.m_frameLimit == 0 || count < m_desc.m_frameLimit);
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
    REALITY_LOG(LogScene, Info, "Closing after {} frames, {} presented", count, GetPresentedFrames());
    return result;
}

} // namespace reality::engine
