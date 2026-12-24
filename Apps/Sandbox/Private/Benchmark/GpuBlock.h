#pragma once

#include <cstddef>

namespace reality::sandbox
{

// The blocks of the budget of the GPU, in the order of the table of docs/architecture/performance.md.
enum class GpuBlock : std::size_t
{
    Geometry,
    SunShadows,
    LocalShadows, // Only their maps: what it costs to read them is inside of the lighting. See BenchmarkReport.
    Lighting,
    IndirectLighting,
    SkyAndTranslucents,
    PostProcess,
    Other, // Out of the budget: the copy to the window, Dear ImGui and what is not known.
    Count,
};

inline constexpr std::size_t kGpuBlockCount = static_cast<std::size_t>(GpuBlock::Count);

} // namespace reality::sandbox
