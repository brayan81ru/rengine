#include "Application/FramePresenter.h"

#include "Scene/SceneLog.h"

#include <RealityCore/Log/Log.h>
#include <RealityEngine/Application/FrameProxy.h>
#include <RealityEngine/Application/FrameRenderer.h>
#include <RealityEngine/Application/FrameReport.h>
#include <RealityEngine/Application/GraphicsHost.h>
#include <RealityEngine/Application/IFrameObserver.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRHI/Swapchain/Swapchain.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderer/Renderer/SceneRendererStats.h>

#include <algorithm>
#include <chrono>
#include <exception>

namespace reality::engine
{

FramePresenter::FramePresenter(GraphicsHost& graphics, FrameRenderer& renderer, IFrameObserver* observer) noexcept
    : m_graphics(graphics)
    , m_renderer(renderer)
    , m_observer(observer)
{
}

void FramePresenter::Render(const FrameProxy& proxy) noexcept
{
    if (m_status.load() == rhi::SwapchainStatus::DeviceLost)
    {
        return;
    }
    // A command of the Render Thread must not throw.
    try
    {
        m_status.store(DrawAndPresent(proxy));
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogScene, Error, "Rendering failed: {}", error.what());
        m_status.store(rhi::SwapchainStatus::DeviceLost);
    }
}

void FramePresenter::RenderLoading(const FrameProxy& proxy, float fraction) noexcept
{
    if (m_status.load() == rhi::SwapchainStatus::DeviceLost)
    {
        return;
    }
    try
    {
        m_status.store(Load(proxy, fraction));
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogScene, Error, "Rendering failed: {}", error.what());
        m_status.store(rhi::SwapchainStatus::DeviceLost);
    }
}

rhi::SwapchainStatus FramePresenter::Load(const FrameProxy& proxy, float fraction)
{
    rhi::FramesInFlight& frames = m_graphics.GetFrames();
    if (!frames.Begin())
    {
        return rhi::SwapchainStatus::DeviceLost;
    }
    m_renderer.BeginFrame(frames);
    rhi::Swapchain& swapchain = m_graphics.GetSwapchain();
    if (!m_renderer.ApplyResources(proxy) || !m_renderer.DrawWarmup(proxy, swapchain.GetFormat()))
    {
        frames.End();
        return rhi::SwapchainStatus::DeviceLost;
    }
    m_pendingPipelines.store(m_renderer.GetPipelines().GetStats().pendingCount);
    rhi::SwapchainStatus status = swapchain.BeginFrame(proxy.m_framebufferSize);
    if (status == rhi::SwapchainStatus::Ready)
    {
        m_renderer.DrawStartup(*swapchain.GetBackBuffer(), swapchain.GetGeneration(), fraction);
        status = swapchain.Present();
    }
    frames.End();
    return status;
}

void FramePresenter::CheckFrames(std::uint32_t frameCount) noexcept
{
    m_framesToCheck = frameCount;
    m_worstChecked = 0.0;
    m_lastPresent = std::chrono::steady_clock::now();
}

void FramePresenter::LogFrameTimes() const
{
    const auto mean = [](const Times& times) {
        return times.count != 0 ? times.total / static_cast<double>(times.count) : 0.0;
    };
    REALITY_LOG(LogScene, Info,
                "Frame times: {} while compiling, mean {:.2f} ms and worst {:.2f} ms; {} after, mean {:.2f} ms and worst "
                "{:.2f} ms",
                m_compiling.count, mean(m_compiling), m_compiling.worst, m_idle.count, mean(m_idle), m_idle.worst);
}

rhi::SwapchainStatus FramePresenter::RenderStartup(rhi::Extent2D framebufferSize, float fraction)
{
    rhi::FramesInFlight& frames = m_graphics.GetFrames();
    if (!frames.Begin())
    {
        m_status.store(rhi::SwapchainStatus::DeviceLost);
        return rhi::SwapchainStatus::DeviceLost;
    }
    rhi::Swapchain& swapchain = m_graphics.GetSwapchain();
    rhi::SwapchainStatus status = swapchain.BeginFrame(framebufferSize);
    if (status == rhi::SwapchainStatus::Ready)
    {
        m_renderer.DrawStartup(*swapchain.GetBackBuffer(), swapchain.GetGeneration(), fraction);
        status = swapchain.Present();
    }
    frames.End();
    m_status.store(status);
    return status;
}

rhi::SwapchainStatus FramePresenter::DrawAndPresent(const FrameProxy& proxy)
{
    rhi::FramesInFlight& frames = m_graphics.GetFrames();
    if (!frames.Begin())
    {
        return rhi::SwapchainStatus::DeviceLost;
    }
    m_renderer.BeginFrame(frames);
    // Before anything that may skip the frame: the changes of the resources are given only once.
    if (!m_renderer.ApplyResources(proxy))
    {
        frames.End();
        return rhi::SwapchainStatus::DeviceLost;
    }

    rhi::Swapchain& swapchain = m_graphics.GetSwapchain();
    rhi::SwapchainStatus status = swapchain.BeginFrame(proxy.m_framebufferSize);
    if (status == rhi::SwapchainStatus::Ready)
    {
        // Without the waits for the GPU and for the presentation.
        const auto start = std::chrono::steady_clock::now();
        const bool isDrawn =
            m_renderer.Draw(*swapchain.GetBackBuffer(), swapchain.GetGeneration(), proxy);
        m_frameStats.renderMilliseconds =
            std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count();
        m_frameStats.scene = m_renderer.GetSceneStats();
        const auto timings = m_renderer.GetGpuTimings();
        m_frameStats.gpu.assign(timings.begin(), timings.end());
        m_frameStats.graphNumber = m_renderer.GetGraphNumber();
        m_frameStats.timedGraphNumber = m_renderer.GetTimedGraphNumber();
        m_exchange.Publish(m_frameStats);
        const bool hasScene = isDrawn && !proxy.m_texturePreview && proxy.m_scene.camera && proxy.m_scene.environment
            && m_frameStats.scene.draws != 0;
        if (hasScene)
        {
            ++m_sceneFrames;
        }
        status = swapchain.Present();
        const bool isPresented = status == rhi::SwapchainStatus::Ready;
        if (isPresented)
        {
            ++m_presentedFrames;
            const auto now = std::chrono::steady_clock::now();
            if (m_lastPresent != std::chrono::steady_clock::time_point{})
            {
                Times& times = m_renderer.GetPipelines().GetStats().pendingCount != 0 ? m_compiling : m_idle;
                const double milliseconds = std::chrono::duration<double, std::milli>(now - m_lastPresent).count();
                ++times.count;
                times.total += milliseconds;
                times.worst = std::max(times.worst, milliseconds);
                if (m_framesToCheck != 0)
                {
                    --m_framesToCheck;
                    m_worstChecked = std::max(m_worstChecked, milliseconds);
                }
            }
            m_lastPresent = now;
        }
        if (m_observer != nullptr)
        {
            m_observer->OnFrameDrawn({.m_tag = proxy.m_tag,
                                      .m_stats = m_frameStats,
                                      .m_graphNumber = m_renderer.GetGraphNumber(),
                                      .m_timedGraphNumber = m_renderer.GetTimedGraphNumber(),
                                      .m_hasScene = hasScene,
                                      .m_isPresented = isPresented});
        }
        if (!isDrawn)
        {
            status = rhi::SwapchainStatus::DeviceLost;
        }
    }
    frames.End();
    return status;
}

} // namespace reality::engine
