#include "SandboxFrameRenderer.h"

#include "Benchmark/BenchmarkRecorder.h"
#include "GraphicsContext.h"
#include "SandboxLog.h"
#include "SandboxProxy.h"
#include "SandboxRenderer.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRHI/Swapchain/Swapchain.h>

#include <chrono>
#include <exception>

namespace reality::sandbox
{

SandboxFrameRenderer::SandboxFrameRenderer(GraphicsContext& graphics, SandboxRenderer& renderer,
                                           BenchmarkRecorder* recorder) noexcept
    : m_graphics(graphics)
    , m_renderer(renderer)
    , m_recorder(recorder)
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
    if (!m_renderer.ApplyAssets(proxy.scene.assets) || !m_renderer.ApplyTextures(proxy.imgui))
    {
        frames.End();
        return rhi::SwapchainStatus::DeviceLost;
    }

    rhi::Swapchain& swapchain = m_graphics.GetSwapchain();
    rhi::SwapchainStatus status = swapchain.BeginFrame(proxy.framebufferSize);
    if (status == rhi::SwapchainStatus::Ready)
    {
        // Without the waits for the GPU and for the presentation.
        const auto start = std::chrono::steady_clock::now();
        const bool isDrawn = m_renderer.Draw(swapchain, proxy);
        m_frameStats.renderMilliseconds =
            std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count();
        m_frameStats.scene = m_renderer.GetSceneStats();
        const auto timings = m_renderer.GetGpuTimings();
        m_frameStats.gpu.assign(timings.begin(), timings.end());
        m_exchange.Publish(m_frameStats);
        if (isDrawn && proxy.scene.camera)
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
        if (m_recorder != nullptr && proxy.benchmark)
        {
            m_recorder->AddGpu(m_renderer.GetTimedGraphNumber(), timings);
            m_recorder->AddFrame(*proxy.benchmark, m_renderer.GetGraphNumber(), m_frameStats.renderMilliseconds);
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
