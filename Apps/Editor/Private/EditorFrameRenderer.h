#pragma once

#include <RealityEngine/Stats/FrameStatsExchange.h>
#include <RealityRHI/Swapchain/SwapchainStatus.h>

#include <atomic>
#include <cstdint>

namespace reality::editorapp
{

class EditorGraphics;
class EditorRenderer;
struct EditorProxy;

// A frame on the Render Thread: waits for the GPU, applies the resources, draws the proxy and presents it. The Game Thread
// learns how it went from the atomics, in a later frame.
//
// Lifetime: the EditorGraphics and the EditorRenderer must outlive it.
// Threads: Render on the Render Thread. The getters from any thread. ResetStatus after a RenderThread::Flush.
class EditorFrameRenderer
{
public:
    EditorFrameRenderer(EditorGraphics& graphics, EditorRenderer& renderer) noexcept;

    // Never throws. After DeviceLost it does nothing.
    void Render(const EditorProxy& proxy) noexcept;

    // Of the last frame. DeviceLost also stands for any other failure that does not let it go on, with the reason logged.
    rhi::SwapchainStatus GetStatus() const noexcept { return m_status.load(); }

    std::uint64_t GetPresentedFrames() const noexcept { return m_presentedFrames.load(); }

    // Of the last drawn frame, for the panels.
    engine::FrameStatsExchange& GetStats() noexcept { return m_stats; }

    // With a new swapchain after SurfaceLost.
    void ResetStatus() noexcept { m_status.store(rhi::SwapchainStatus::Ready); }

private:
    rhi::SwapchainStatus DrawAndPresent(const EditorProxy& proxy);

    EditorGraphics& m_graphics;
    EditorRenderer& m_renderer;
    std::atomic<rhi::SwapchainStatus> m_status{rhi::SwapchainStatus::Ready};
    std::atomic<std::uint64_t> m_presentedFrames{0};
    engine::FrameStatsExchange m_stats;
    engine::FrameStats m_frameStats; // Of the Render Thread.
};

} // namespace reality::editorapp
