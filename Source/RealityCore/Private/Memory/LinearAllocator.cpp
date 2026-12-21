#include <RealityCore/Memory/LinearAllocator.h>

#include "BumpAllocation.h"

#include <RealityCore/Assert/Assert.h>

namespace reality::core
{

LinearAllocator::LinearAllocator(std::size_t capacity)
    : m_memory(new std::byte[capacity]) // Deliberately not value-initialized.
{
    REALITY_ASSERT_MSG(capacity > 0, "capacity must not be zero");
    m_stats.m_capacityBytes = capacity;
}

void* LinearAllocator::Allocate(std::size_t size, std::size_t alignment) noexcept
{
    return BumpAllocate(m_memory.get(), m_stats, size, alignment);
}

void LinearAllocator::Reset() noexcept
{
    m_stats.m_usedBytes = 0;
    m_stats.m_allocationCount = 0;
}

bool LinearAllocator::Owns(const void* pointer) const noexcept
{
    return IsInBlock(m_memory.get(), m_stats.m_capacityBytes, pointer);
}

} // namespace reality::core
