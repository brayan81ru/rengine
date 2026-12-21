#pragma once

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Memory/MemoryStats.h>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>

namespace reality::core
{

// Allocation step shared by the bump allocators. stats.m_usedBytes is the offset into block.
[[nodiscard]] inline void* BumpAllocate(std::byte* block, MemoryStats& stats, std::size_t size,
                                        std::size_t alignment) noexcept
{
    const bool valid = size > 0 && std::has_single_bit(alignment);
    REALITY_ASSERT_MSG(valid, "size must not be zero and alignment must be a power of two");
    if (!valid)
    {
        return nullptr;
    }

    // Align the real address, not the offset: the block itself is only new-aligned.
    std::byte* const top = block + stats.m_usedBytes;
    const std::size_t padding = static_cast<std::size_t>(0 - reinterpret_cast<std::uintptr_t>(top)) & (alignment - 1);

    // Written with subtractions so that huge sizes and alignments cannot overflow.
    const std::size_t available = stats.m_capacityBytes - stats.m_usedBytes;
    if (padding > available || size > available - padding)
    {
        ++stats.m_failedAllocationCount;
        return nullptr;
    }

    stats.m_usedBytes += padding + size;
    stats.m_peakBytes = std::max(stats.m_peakBytes, stats.m_usedBytes);
    ++stats.m_allocationCount;
    return top + padding;
}

// True if pointer is in [begin, begin + size). Compares addresses, so any pointer is accepted.
[[nodiscard]] inline bool IsInBlock(const std::byte* begin, std::size_t size, const void* pointer) noexcept
{
    // Addresses below begin wrap around to a huge offset.
    return reinterpret_cast<std::uintptr_t>(pointer) - reinterpret_cast<std::uintptr_t>(begin) < size;
}

} // namespace reality::core
