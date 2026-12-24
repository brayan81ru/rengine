#pragma once

#include <cstddef>

namespace reality::sandbox
{

// Which frame of the benchmark one is, so that the Render Thread knows whose times it measures.
struct BenchmarkFrame
{
    std::size_t pass = 0; // Of BenchmarkRun.
    std::size_t index = 0; // Of those that are measured in the pass.
    bool isMeasured = false; // Otherwise it warms up: caches, pipelines and the clocks of the GPU.
};

} // namespace reality::sandbox
