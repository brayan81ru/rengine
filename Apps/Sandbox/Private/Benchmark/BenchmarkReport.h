#pragma once

#include "BenchmarkScenario.h"

#include <RealityRHI/Platform/Extent2D.h>

#include <cstddef>
#include <span>
#include <string>

namespace reality::sandbox
{

class BenchmarkRecorder;

// The report of the benchmark, against the budgets of docs/architecture/performance.md.
//
// Each scenario has the passes of BenchmarkPass over the same way. The frame and the threads are of the first one, and the
// blocks of the GPU, of the second one. What the lighting costs less in the third one, frame by frame, is what it costs to read
// the shadows of the point and spot lights, which the GPU cannot measure apart because they are read inside of the loop of
// the lights.
class BenchmarkReport
{
public:
    struct Machine
    {
        std::string gpu;
        std::string driver;
        std::string build;
        std::string profile; // sys.Scalability.Profile.
        rhi::Extent2D extent;
    };

    BenchmarkReport() = delete;

    // Markdown, for people. recorder: kBenchmarkPassCount passes for each scenario.
    static std::string MakeText(const Machine& machine, std::span<const BenchmarkScenario> scenarios,
                                const BenchmarkRecorder& recorder);

    // Every frame, for plots: separated by commas, with a point for the decimals.
    static std::string MakeTable(std::span<const BenchmarkScenario> scenarios, const BenchmarkRecorder& recorder);
};

} // namespace reality::sandbox
