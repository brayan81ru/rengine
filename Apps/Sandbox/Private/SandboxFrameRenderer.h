#pragma once

#include <RealityEngine/Stats/FrameStats.h>
#include <RealityEngine/Stats/FrameStatsExchange.h>
#include <RealityRHI/Swapchain/SwapchainStatus.h>

#include <atomic>
#include <cstdint>

namespace reality::sandbox
{

class BenchmarkRecorder;
class GraphicsContext;
class SandboxRenderer;
struct SandboxProxy;

// A frame on the Render Thread: waits for the GPU, draws the proxy and presents it. The Game Thread learns
// how it went from the atomics, in a later frame.
//
// Lifetime: the GraphicsContext and the renderer must outlive it.
// Threads: Render on the Render Thread. The getters from any thread. ResetStatus after a RenderThread::Flush.
class SandboxFrameRenderer
{
public:
    // recorder: nullptr, or who keeps the times of the frames of the benchmark. It must outlive it.
    SandboxFrameRenderer(GraphicsContext& graphics, SandboxRenderer& renderer, BenchmarkRecorder* recorder) noexcept;

    // Never throws. After DeviceLost it does nothing.
    void Render(const SandboxProxy& proxy) noexcept;

    // Of the last frame. DeviceLost also stands for any other failure that does not let it go on, with the
    // reason logged.
    rhi::SwapchainStatus GetStatus() const noexcept { return m_status.load(); }

    std::uint64_t GetPresentedFrames() const noexcept { return m_presentedFrames.load(); }

    // Frames that showed the 3D scene with meshes and sky.
    std::uint64_t GetSceneFrames() const noexcept { return m_sceneFrames.load(); }

    // Of the last 3D frame.
    std::uint32_t GetDraws() const noexcept { return m_draws.load(); }
    std::uint64_t GetTriangles() const noexcept { return m_triangles.load(); }

    // Of the last drawn frames, for the statistics of the Game Thread.
    const engine::FrameStatsExchange& GetStats() const noexcept { return m_exchange; }

    // With a new swapchain after SurfaceLost.
    void ResetStatus() noexcept { m_status.store(rhi::SwapchainStatus::Ready); }

private:
    rhi::SwapchainStatus DrawAndPresent(const SandboxProxy& proxy);

    GraphicsContext& m_graphics;
    SandboxRenderer& m_renderer;
    BenchmarkRecorder* m_recorder;
    engine::FrameStatsExchange m_exchange;
    engine::FrameStats m_frameStats; // Kept to reuse its memory.
    std::atomic<rhi::SwapchainStatus> m_status{rhi::SwapchainStatus::Ready};
    std::atomic<std::uint64_t> m_presentedFrames{0};
    std::atomic<std::uint64_t> m_sceneFrames{0};
    std::atomic<std::uint64_t> m_triangles{0};
    std::atomic<std::uint32_t> m_draws{0};
};

} // namespace reality::sandbox
