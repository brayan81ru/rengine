#pragma once

#include <cstdint>

namespace reality::rendercore
{

// What a TransientAllocator reads in each Acquire. See the CVars in TransientResourcePool.h.
struct TransientSettings
{
    bool isAliasingEnabled = true;
    std::uint64_t heapBytes = 0; // Of each heap.
    std::uint64_t retainedGraphs = 1;
};

} // namespace reality::rendercore
