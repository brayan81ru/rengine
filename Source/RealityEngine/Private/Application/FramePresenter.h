#pragma once

#include <RealityEngine/Stats/FrameStats.h>
#include <RealityEngine/Stats/FrameStatsExchange.h>
#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRHI/Swapchain/SwapchainStatus.h>

#include <atomic>
#include <chrono>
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

    // A frame of the startup screen, on the thread that submits: the main one, while there is no Render Thread. It does not
    // count as a presented frame.
    rhi::SwapchainStatus RenderStartup(rhi::Extent2D framebufferSize, float fraction);

    // A frame before the first one is shown, on the Render Thread: applies the resources and draws the proxy out of
    // sight and presents the startup screen, also into a hidden window: the first images of a swapchain take long, and
    // that is paid here. Not a presented frame either.
    void RenderLoading(const FrameProxy& proxy, float fraction) noexcept;

    // Still being compiled at the last RenderLoading.
    std::uint32_t GetPendingPipelines() const noexcept { return m_pendingPipelines.load(); }

    // The time of each of the next frameCount presented frames is checked, counting from now. After a
    // RenderThread::Flush.
    void CheckFrames(std::uint32_t frameCount) noexcept;
    double GetWorstCheckedFrame() const noexcept { return m_worstChecked; } // Milliseconds. After a Flush.

    // Of the last frame. DeviceLost also stands for any other failure that does not let it go on, with the reason logged.
    rhi::SwapchainStatus GetStatus() const noexcept { return m_status.load(); }
    void ResetStatus() noexcept { m_status.store(rhi::SwapchainStatus::Ready); } // With a new swapchain.

    std::uint64_t GetPresentedFrames() const noexcept { return m_presentedFrames.load(); }
    std::uint64_t GetSceneFrames() const noexcept { return m_sceneFrames.load(); }

    // The time between presented frames while pipelines were being compiled and after that, to say what compiling costs.
    // After a RenderThread::Flush.
    void LogFrameTimes() const;
    const FrameStatsExchange& GetStats() const noexcept { return m_exchange; }

private:
    rhi::SwapchainStatus DrawAndPresent(const FrameProxy& proxy);
    rhi::SwapchainStatus Load(const FrameProxy& proxy, float fraction);

    GraphicsHost& m_graphics;
    FrameRenderer& m_renderer;
    IFrameObserver* m_observer; // May be null.
    std::atomic<rhi::SwapchainStatus> m_status{rhi::SwapchainStatus::Ready};
    std::atomic<std::uint64_t> m_presentedFrames{0};
    std::atomic<std::uint64_t> m_sceneFrames{0};
    std::atomic<std::uint32_t> m_pendingPipelines{0};
    std::uint32_t m_framesToCheck = 0; // Of the Render Thread, as the one below.
    double m_worstChecked = 0.0;
    FrameStatsExchange m_exchange;
    FrameStats m_frameStats; // Of the Render Thread, kept to reuse its memory.

    struct Times
    {
        std::uint64_t count = 0;
        double total = 0.0; // Milliseconds.
        double worst = 0.0;
    };
    Times m_compiling{}; // Of the Render Thread, as the two below.
    Times m_idle{};
    std::chrono::steady_clock::time_point m_lastPresent{}; // Zero before the first one.
};

} // namespace reality::engine
