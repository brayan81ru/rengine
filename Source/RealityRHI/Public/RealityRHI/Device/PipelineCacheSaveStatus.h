#pragma once

#include <cstdint>

namespace reality::rhi
{

// Result of PipelineCacheFile::Save.
enum class PipelineCacheSaveStatus : std::uint8_t
{
    Written,
    Unchanged, // The file already has the same data, and was not touched.
    Disabled,  // By r.PipelineCache.Enabled.
    Failed     // The previous file, if any, is intact.
};

} // namespace reality::rhi
