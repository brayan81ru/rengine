#include <RealityCore/Memory/PoolAllocator.h>

#include "BumpAllocation.h"

#include <RealityCore/Assert/Assert.h>

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>

namespace reality::core
{
namespace
{

// Free blocks hold the address of the next one. memcpy, because blockAlignment may be smaller
// than the alignment of a pointer.
void* ReadLink(const void* block) noexcept
{
    void* next = nullptr;
    std::memcpy(&next, block, sizeof(next));
    return next;
}

void WriteLink(void* block, void* next) noexcept
{
    std::memcpy(block, &next, sizeof(next));
}

} // namespace

PoolAllocator::PoolAllocator(std::size_t blockSize, std::size_t blockAlignment, std::size_t blockCount)
{
    const bool valid = blockSize > 0 && blockCount > 0 && std::has_single_bit(blockAlignment);
    REALITY_ASSERT_MSG(valid, "block size and count must not be zero, alignment must be a power of two");
    if (!valid)
    {
        return; // An empty pool: every Allocate fails.
    }

    constexpr std::size_t maxSize = std::numeric_limits<std::size_t>::max();
    const std::size_t slack = blockAlignment - 1;
    const std::size_t minimumSize = std::max(blockSize, sizeof(void*));
    if (minimumSize > maxSize - slack)
    {
        throw std::bad_alloc();
    }
    m_blockSize = (minimumSize + slack) & ~slack;
    // slack is added so that the first block can be aligned by its real address.
    if (blockCount > (maxSize - slack) / m_blockSize)
    {
        throw std::bad_alloc();
    }
    const std::size_t blockBytes = m_blockSize * blockCount;

    m_memory.reset(new std::byte[blockBytes + slack]); // Deliberately not value-initialized.
    m_live.reset(new bool[blockCount]());
    const std::size_t padding =
        static_cast<std::size_t>(0 - reinterpret_cast<std::uintptr_t>(m_memory.get())) & slack;
    m_firstBlock = m_memory.get() + padding;
    m_stats.m_capacityBytes = blockBytes;

    // Linked from the last block, so that a new pool hands them out in address order.
    for (std::size_t i = blockCount; i > 0; --i)
    {
        std::byte* const block = m_firstBlock + (i - 1) * m_blockSize;
        WriteLink(block, m_freeList);
        m_freeList = block;
    }
}

PoolAllocator::~PoolAllocator()
{
    REALITY_ASSERT_MSG(m_stats.m_allocationCount == 0, "pool destroyed with live blocks");
}

void* PoolAllocator::Allocate() noexcept
{
    if (m_freeList == nullptr)
    {
        ++m_stats.m_failedAllocationCount;
        return nullptr;
    }
    std::byte* const block = static_cast<std::byte*>(m_freeList);
    m_freeList = ReadLink(block);
    m_live[static_cast<std::size_t>(block - m_firstBlock) / m_blockSize] = true;

    m_stats.m_usedBytes += m_blockSize;
    m_stats.m_peakBytes = std::max(m_stats.m_peakBytes, m_stats.m_usedBytes);
    ++m_stats.m_allocationCount;
    return block;
}

void PoolAllocator::Free(void* block) noexcept
{
    if (block == nullptr)
    {
        return;
    }

    // A rejected pointer leaves the pool untouched, so the free list cannot be corrupted.
    const bool owned = Owns(block);
    const std::size_t offset = owned ? static_cast<std::size_t>(static_cast<std::byte*>(block) - m_firstBlock) : 0;
    const bool isBlockStart = owned && offset % m_blockSize == 0;
    REALITY_ASSERT_MSG(isBlockStart, "not the start of a block of this pool");
    if (!isBlockStart)
    {
        return;
    }
    const std::size_t index = offset / m_blockSize;
    const bool isLive = m_live[index];
    REALITY_ASSERT_MSG(isLive, "block freed twice");
    if (!isLive)
    {
        return;
    }

    m_live[index] = false;
    WriteLink(block, m_freeList);
    m_freeList = block;
    m_stats.m_usedBytes -= m_blockSize;
    --m_stats.m_allocationCount;
}

bool PoolAllocator::Owns(const void* pointer) const noexcept
{
    return IsInBlock(m_firstBlock, m_stats.m_capacityBytes, pointer);
}

} // namespace reality::core
