#pragma once

#include <RealityEngine/Stats/FrameStats.h>
#include <RealityEngine/Stats/FrameStatsExchange.h>
#include <RealityRHI/Swapchain/SwapchainStatus.h>

#include <atomic>
#include <cstdint>

namespace reality::engine
{

class FrameRenderer;
class GraphicsHost;
class IFrameObserver;
struct FrameProxy;

// A frame on the Render Thread: waits for the GPU, applies the resources, draws the proxy and presents it. The Game Thread
// learns how it went from the atomics, in a later frame.
//
// Ownership: ApplicationHost. The GraphicsHost, the FrameRenderer and the observer must outlive it.
// Threads: Render on the Render Thread. The getters from any thread. ResetStatus after a RenderThread::Flush.
class FramePresenter
{
public:
    FramePresenter(GraphicsHost& graphics, FrameRenderer& renderer, IFrameObserver* observer) noexcept;

    FramePresenter(const FramePresenter&) = delete;
    FramePresenter& operator=(const FramePresenter&) = delete;

    void Render(const FrameProxy& proxy) noexcept; // After DeviceLost it does nothing.

    // Of the last frame. DeviceLost also stands for any other failure that does not let it go on, with the reason logged.
    rhi::SwapchainStatus GetStatus() const noexcept { return m_status.load(); }
    void ResetStatus() noexcept { m_status.store(rhi::SwapchainStatus::Ready); } // With a new swapchain.

    std::uint64_t GetPresentedFrames() const noexcept { return m_presentedFrames.load(); }
    std::uint64_t GetSceneFrames() const noexcept { return m_sceneFrames.load(); }
    const FrameStatsExchange& GetStats() const noexcept { return m_exchange; }

private:
    rhi::SwapchainStatus DrawAndPresent(const FrameProxy& proxy);

    GraphicsHost& m_graphics;
    FrameRenderer& m_renderer;
    IFrameObserver* m_observer; // May be null.
    std::atomic<rhi::SwapchainStatus> m_status{rhi::SwapchainStatus::Ready};
    std::atomic<std::uint64_t> m_presentedFrames{0};
    std::atomic<std::uint64_t> m_sceneFrames{0};
    FrameStatsExchange m_exchange;
    FrameStats m_frameStats; // Of the Render Thread, kept to reuse its memory.
};

} // namespace reality::engine
