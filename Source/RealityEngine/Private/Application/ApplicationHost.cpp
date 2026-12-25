#include <RealityEngine/Application/ApplicationHost.h>

#include "Application/FramePresenter.h"
#include "Scene/SceneLog.h"

#include <RealityCore/Log/Log.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEngine/Application/ApplicationFrame.h>
#include <RealityEngine/Application/FrameRenderer.h>
#include <RealityEngine/Application/GraphicsHost.h>
#include <RealityEngine/Application/IApplicationClient.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/PipelineCacheFile.h>
#include <RealityRHI/Platform/Window.h>
#include <RealityRHI/Platform/WindowSystem.h>
#include <RealityRHI/Swapchain/Swapchain.h>
#include <RealityRenderCore/RenderThread/RenderThread.h>
#include <RealityRenderCore/Shaders/PipelineCacheSaver.h>
#include <RealityRenderCore/Shaders/PipelineKey.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>

#include <chrono>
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
    // Already now, so that a crash does not lose what was compiled. A failure is logged and changes nothing.
    if (host->m_pipelineCache)
    {
        host->m_pipelineSaver = std::make_unique<rendercore::PipelineCacheSaver>(
            *host->m_pipelineCache, host->m_renderer->GetPipelines(), *host->m_workers);
        host->m_pipelineSaver->SaveNow();
    }
    return host;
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
        m_renderThread->Flush();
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
        isRunning = client.Update({.m_number = count + 1,
                                   .m_now = now,
                                   .m_elapsedSeconds = elapsed,
                                   .m_events = events,
                                   .m_isCloseRequested = isCloseRequested,
                                   .m_stats = m_stats},
                                  proxy);
        if (isRunning)
        {
            m_renderThread->EndFrame([this, frame] { m_presenter->Render(m_proxies.Read(frame)); });
        }
        else
        {
            m_renderThread->EndFrame([] {});
        }
        // Once there is something to see in it.
        if (!m_isWindowShown && m_presenter->GetPresentedFrames() > 1)
        {
            window.Show();
            m_isWindowShown = true;
            // It drew with what was loaded.
            if (m_pipelineCache)
            {
                m_pipelineCache->ConfirmLoad();
            }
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
    if (m_pipelineSaver)
    {
        m_pipelineSaver->SaveNow();
        // Closing properly is not a crash, even before the first frame.
        m_pipelineCache->ConfirmLoad();
    }
    REALITY_LOG(LogScene, Info, "Closing after {} frames, {} presented", count, GetPresentedFrames());
    return result;
}

} // namespace reality::engine
