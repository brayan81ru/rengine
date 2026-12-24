#pragma once

#include <cstdint>

namespace reality::rhi
{

// Of a BlasPool, after its last Submit. Without those that have been released.
struct BlasPoolStats
{
    std::uint32_t count = 0; // Built.
    std::uint32_t compactedCount = 0;
    std::uint32_t pendingCompactionCount = 0; // Waiting for the GPU. 0 some frames after the last build.
    std::uint64_t byteSize = 0; // Of the structures in use now.
    std::uint64_t uncompactedByteSize = 0; // What the same ones would use without compaction.
};

} // namespace reality::rhi
