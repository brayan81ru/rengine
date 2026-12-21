#include <RealityCore/Memory/StackAllocator.h>

#include "BumpAllocation.h"

#include <RealityCore/Assert/Assert.h>

namespace reality::core
{

StackAllocator::StackAllocator(std::size_t capacity)
    : m_memory(new std::byte[capacity]) // Deliberately not value-initialized.
{
    REALITY_ASSERT_MSG(capacity > 0, "capacity must not be zero");
    m_stats.m_capacityBytes = capacity;
}

void* StackAllocator::Allocate(std::size_t size, std::size_t alignment) noexcept
{
    return BumpAllocate(m_memory.get(), m_stats, size, alignment);
}

StackAllocator::Marker StackAllocator::GetMarker() const noexcept
{
    Marker marker;
    marker.m_usedBytes = m_stats.m_usedBytes;
    marker.m_allocationCount = m_stats.m_allocationCount;
    return marker;
}

void StackAllocator::FreeToMarker(const Marker& marker) noexcept
{
    const bool belowTop =
        marker.m_usedBytes <= m_stats.m_usedBytes && marker.m_allocationCount <= m_stats.m_allocationCount;
    REALITY_ASSERT_MSG(belowTop, "the marker is above the top of the stack");
    if (!belowTop)
    {
        return;
    }
    m_stats.m_usedBytes = marker.m_usedBytes;
    m_stats.m_allocationCount = marker.m_allocationCount;
}

bool StackAllocator::Owns(const void* pointer) const noexcept
{
    return IsInBlock(m_memory.get(), m_stats.m_capacityBytes, pointer);
}

} // namespace reality::core
