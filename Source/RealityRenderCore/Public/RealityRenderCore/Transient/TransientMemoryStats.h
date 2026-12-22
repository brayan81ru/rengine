#pragma once

#include <cstdint>

namespace reality::rendercore
{

// GPU memory of a TransientResourcePool, in bytes. A plain copyable snapshot.
struct TransientMemoryStats
{
    // Of the last graph. Without aliasing it would need requestedBytes; it needs usedBytes.
    std::uint64_t requestedBytes = 0;
    std::uint64_t usedBytes = 0; // Memory that several resources share counts once.

    std::uint64_t allocatedBytes = 0; // Everything the pool keeps, in use or not.
    std::uint32_t resourceCount = 0;  // Of the last graph.
    std::uint32_t heapCount = 0;      // Kept by the pool.
};

} // namespace reality::rendercore
