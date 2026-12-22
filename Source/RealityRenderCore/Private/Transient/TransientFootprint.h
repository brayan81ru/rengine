#pragma once

#include <cstdint>

namespace reality::rendercore
{

// The memory that a virtual resource needs.
struct TransientFootprint
{
    std::uint64_t size = 0;
    std::uint64_t alignment = 1;
    bool canPlace = false; // In a heap, see rhi::HeapSupport.
};

} // namespace reality::rendercore
