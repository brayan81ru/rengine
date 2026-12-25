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
#include <RealityRenderer/Renderer/SceneRendererStats.h>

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
        m_exchange.Publish(m_frameStats);
        const bool hasScene = isDrawn && proxy.m_scene.camera && proxy.m_scene.environment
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
