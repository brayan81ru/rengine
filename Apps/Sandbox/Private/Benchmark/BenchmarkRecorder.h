#pragma once

#include "BenchmarkFrame.h"
#include "FrameSample.h"

#include <RealityRenderCore/RDG/RdgGroupTiming.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace reality::sandbox
{

// Keeps the times of every frame of the benchmark. Those of the GPU come some frames later: they are given back to their
// own frame, so that the same frame of two passes can be compared.
//
// Threads: AddFrame and AddGpu on the Render Thread. AddGameThread on the Game Thread, also meanwhile: it writes other fields.
// The rest, with the Render Thread idle.
class BenchmarkRecorder
{
public:
    BenchmarkRecorder(std::size_t passCount, std::size_t frameCount);

    // milliseconds: of the work of the Game Thread for a frame.
    void AddGameThread(const BenchmarkFrame& frame, float milliseconds);

    // After every frame that was drawn, in order. graph: its number for rendercore::RdgGpuTimer.
    void AddFrame(const BenchmarkFrame& frame, std::uint64_t graph, float renderMilliseconds);

    // The times of the passes of an older graph. The same ones may be given again.
    void AddGpu(std::uint64_t graph, std::span<const rendercore::RdgGroupTiming> timings);

    std::span<const FrameSample> GetPass(std::size_t pass) const;

    // Milliseconds of all the measured frames of a pass of the benchmark, by the block and the name of each pass of the render
    // graph.
    using PassTimes = std::map<std::pair<GpuBlock, std::string>, double>;
    const PassTimes& GetPassTimes(std::size_t pass) const { return m_passTimes[pass]; }

private:
    using Clock = std::chrono::steady_clock;

    struct Pending
    {
        std::uint64_t graph = 0;
        BenchmarkFrame frame;
    };

    FrameSample& GetSample(const BenchmarkFrame& frame);

    std::size_t m_frameCount;
    std::vector<FrameSample> m_samples; // Of one pass after another.
    std::vector<Pending> m_pending; // Frames without the times of the GPU, oldest first.
    std::optional<Clock::time_point> m_previous;
    std::vector<PassTimes> m_passTimes;
};

} // namespace reality::sandbox
