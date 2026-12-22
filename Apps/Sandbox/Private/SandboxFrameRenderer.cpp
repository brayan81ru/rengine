#include "SandboxFrameRenderer.h"

#include "GraphicsContext.h"
#include "SandboxLog.h"
#include "SandboxProxy.h"
#include "SandboxRenderer.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRHI/Swapchain/Swapchain.h>

#include <exception>

namespace reality::sandbox
{

SandboxFrameRenderer::SandboxFrameRenderer(GraphicsContext& graphics, SandboxRenderer& renderer) noexcept
    : m_graphics(graphics)
    , m_renderer(renderer)
{
}

void SandboxFrameRenderer::Render(const SandboxProxy& proxy) noexcept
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
        REALITY_LOG(LogSandbox, Error, "Rendering failed: {}", error.what());
        m_status.store(rhi::SwapchainStatus::DeviceLost);
    }
}

rhi::SwapchainStatus SandboxFrameRenderer::DrawAndPresent(const SandboxProxy& proxy)
{
    rhi::FramesInFlight& frames = m_graphics.GetFrames();
    if (!frames.Begin())
    {
        return rhi::SwapchainStatus::DeviceLost;
    }
    m_renderer.BeginFrame(frames);
    // Before anything that may skip the frame: the changes of the assets are given only once.
    if (!m_renderer.ApplyAssets(proxy.scene.assets))
    {
        frames.End();
        return rhi::SwapchainStatus::DeviceLost;
    }

    rhi::Swapchain& swapchain = m_graphics.GetSwapchain();
    rhi::SwapchainStatus status = swapchain.BeginFrame(proxy.framebufferSize);
    if (status == rhi::SwapchainStatus::Ready)
    {
        const bool isDrawn = m_renderer.Draw(swapchain, proxy);
        if (isDrawn && proxy.state.view == SandboxView::Scene && proxy.scene.camera)
        {
            const renderer::SceneRendererStats& stats = m_renderer.GetSceneStats();
            m_draws.store(stats.draws);
            m_triangles.store(stats.triangles);
            if (stats.draws != 0 && proxy.scene.environment)
            {
                ++m_sceneFrames;
            }
        }
        status = swapchain.Present();
        if (status == rhi::SwapchainStatus::Ready)
        {
            ++m_presentedFrames;
        }
        if (!isDrawn)
        {
            status = rhi::SwapchainStatus::DeviceLost;
        }
    }
    frames.End();
    return status;
}

} // namespace reality::sandbox
