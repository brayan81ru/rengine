#include "EditorFrameRenderer.h"

#include "EditorGraphics.h"
#include "EditorLog.h"
#include "EditorProxy.h"
#include "EditorRenderer.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRHI/Swapchain/Swapchain.h>

#include <chrono>
#include <exception>

namespace reality::editorapp
{

EditorFrameRenderer::EditorFrameRenderer(EditorGraphics& graphics, EditorRenderer& renderer) noexcept
    : m_graphics(graphics)
    , m_renderer(renderer)
{
}

void EditorFrameRenderer::Render(const EditorProxy& proxy) noexcept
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
        REALITY_LOG(LogEditorApp, Error, "Rendering failed: {}", error.what());
        m_status.store(rhi::SwapchainStatus::DeviceLost);
    }
}

rhi::SwapchainStatus EditorFrameRenderer::DrawAndPresent(const EditorProxy& proxy)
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
    rhi::SwapchainStatus status = swapchain.BeginFrame(proxy.framebufferSize);
    if (status == rhi::SwapchainStatus::Ready)
    {
        const auto start = std::chrono::steady_clock::now();
        const bool isDrawn = m_renderer.Draw(swapchain, proxy);
        m_frameStats.renderMilliseconds =
            std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count();
        m_frameStats.scene = m_renderer.GetSceneStats();
        m_stats.Publish(m_frameStats);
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

} // namespace reality::editorapp
