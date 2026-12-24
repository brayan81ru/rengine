#include "SampleStatistics.h"

#include <algorithm>
#include <cstddef>
#include <numeric>
#include <vector>

namespace reality::sandbox
{

SampleStatistics SampleStatistics::FromSamples(std::span<const float> samples)
{
    if (samples.empty())
    {
        return {};
    }
    SampleStatistics statistics;
    statistics.mean =
        std::accumulate(samples.begin(), samples.end(), 0.0) / static_cast<double>(samples.size());
    std::vector<float> sorted(samples.begin(), samples.end());
    const std::size_t rank = (sorted.size() * 99 + 99) / 100; // Rounded up, from 1.
    const auto place = sorted.begin() + static_cast<std::ptrdiff_t>(rank - 1);
    std::ranges::nth_element(sorted, place);
    statistics.percentile99 = static_cast<double>(*place);
    return statistics;
}

} // namespace reality::sandbox
