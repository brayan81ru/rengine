#pragma once

#include <cstddef>
#include <cstdint>

namespace reality::core
{

// Usage of one allocator. A plain copyable snapshot.
struct MemoryStats
{
    std::size_t m_capacityBytes = 0;
    std::size_t m_usedBytes = 0; // Includes alignment padding and, for pools, whole blocks.
    std::size_t m_peakBytes = 0; // Highest m_usedBytes ever reached. Survives resets.
    std::size_t m_allocationCount = 0; // Live allocations.
    std::uint64_t m_failedAllocationCount = 0; // Requests rejected for lack of space, ever.
};

} // namespace reality::core
