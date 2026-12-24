#pragma once

#include <span>

namespace reality::sandbox
{

// The two numbers that docs/architecture/performance.md publishes of a series of times.
struct SampleStatistics
{
    double mean = 0.0;
    double percentile99 = 0.0; // The least value that 99 % of the samples do not exceed.

    // All 0 without samples.
    static SampleStatistics FromSamples(std::span<const float> samples);
};

} // namespace reality::sandbox
