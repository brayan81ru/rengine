#pragma once

#include <cstdint>

namespace reality::rendercore
{

// What a PipelineLibrary has done since it was created.
struct PipelineLibraryStats
{
    std::uint32_t readyCount = 0; // Different pipelines, of all kinds, with that status now.
    std::uint32_t failedCount = 0;

    // Sum of the time spent in the driver creating them, without loading the shaders. Comparing it between
    // runs shows what rhi::PipelineCacheFile saves. With several workers, it is more than the elapsed time.
    double creationMilliseconds = 0.0;

    // Creations that workers have not finished, or that Update has not adopted yet. It includes the new
    // versions of pipelines that are Ready or Failed.
    std::uint32_t pendingCount = 0;

    // Keys of GetKeys that SetKnownKeys did not give: what the file of the cache lacks.
    std::uint32_t newKeyCount = 0;
};

} // namespace reality::rendercore
