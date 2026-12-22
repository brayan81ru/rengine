#pragma once

#include <cstdint>

namespace reality::rendercore
{

// What a PipelineLibrary has done since it was created.
struct PipelineLibraryStats
{
    std::uint32_t readyCount = 0; // Different pipelines, of both kinds.
    std::uint32_t failedCount = 0;

    // Sum of the time spent in the driver creating them, without loading the shaders. Comparing it between
    // runs shows what rhi::PipelineCacheFile saves.
    double creationMilliseconds = 0.0;
};

} // namespace reality::rendercore
