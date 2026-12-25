#pragma once

#include <cstdint>

namespace reality::rhi
{

// Result of PipelineCacheFile::Load. Only Loaded gives anything to the driver; after any other the run goes
// on, creating pipelines from scratch.
enum class PipelineCacheLoadStatus : std::uint8_t
{
    Loaded,
    Disabled,     // By r.PipelineCache.Enabled.
    Missing,      // No readable file: the usual first run.
    Incompatible, // Written by another GPU, driver or version of the format.
    Corrupt,      // Truncated, or the hash does not match.
    Failed,       // Vulkan rejected it.
    Discarded     // Deleted: too large, or two runs in a row loaded it and did not get to present a frame.
};

} // namespace reality::rhi
