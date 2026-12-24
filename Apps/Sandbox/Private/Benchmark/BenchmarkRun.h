#pragma once

#include "BenchmarkFrame.h"

#include <RealityRHI/Platform/Extent2D.h>

#include <cstddef>
#include <cstdint>
#include <memory>

namespace reality::core
{
class CVarRegistry;
}

namespace reality::rhi
{
struct DeviceCaps;
}

namespace reality::renderer
{
struct SceneRendererStats;
}

namespace reality::sandbox
{

class BenchmarkRecorder;

// The unattended measurement of the reference scene: it goes along VillageRoute once for each pass of BenchmarkReport, with
// a fixed step of time, so that every run draws the same frames, and writes the report. See docs/architecture/performance.md.
//
// CVars, read at the start:
// - sys.Sandbox.Benchmark: measures and quits, in place of the demo.
// - sys.Sandbox.Benchmark.Width, .Height: of the image, whatever the window is. Defaults to 3840x2160.
// - sys.Sandbox.Benchmark.Frames: of each pass. Defaults to 2880.
// - sys.Sandbox.Benchmark.WarmUpFrames: before each pass, still at its start. Defaults to 240.
// - sys.Sandbox.Benchmark.FrameRate: of the game, frames for each second of it. Defaults to 120.
// - sys.Sandbox.Benchmark.Output: folder of Benchmark.md and Benchmark.csv, which is created. Defaults to "Benchmark", in the
//   current one.
//
// While it runs it sets, in the runtime layer: no vertical synchronization, the timings of the GPU for each pass, no window
// of statistics, and the light of each scenario.
//
// Threads: the Game Thread.
class BenchmarkRun
{
public:
    static bool IsRequested();

    explicit BenchmarkRun(core::CVarRegistry& registry);
    ~BenchmarkRun();

    BenchmarkRun(const BenchmarkRun&) = delete;
    BenchmarkRun& operator=(const BenchmarkRun&) = delete;

    // Of what is rendered.
    rhi::Extent2D GetExtent() const noexcept { return m_extent; }

    // Goes to the next frame and sets its CVars. stats: of a recent frame, to know when everything is loaded. false when
    // there are no more.
    bool Advance(const renderer::SceneRendererStats& stats);

    // Of the current frame.
    const BenchmarkFrame& GetFrame() const noexcept { return m_frame; }
    double GetProgress() const noexcept; // Along the way, from 0 to 1.
    double GetTime() const noexcept; // Of the game, seconds.

    BenchmarkRecorder& GetRecorder() noexcept { return *m_recorder; }

    // With the Render Thread idle. false, with the reason logged, if it did not finish or the files cannot be written.
    bool WriteReport(const rhi::DeviceCaps& caps) const;

private:
    void SetPass(std::size_t pass);

    core::CVarRegistry& m_registry;
    rhi::Extent2D m_extent;
    std::size_t m_frameCount;
    std::size_t m_warmUpFrames;
    double m_step; // Seconds.
    std::unique_ptr<BenchmarkRecorder> m_recorder;
    BenchmarkFrame m_frame;
    std::size_t m_waited = 0; // Frames of the warm up.
    std::uint32_t m_loadedAssets = 0;
    bool m_isFinished = false;
};

} // namespace reality::sandbox
