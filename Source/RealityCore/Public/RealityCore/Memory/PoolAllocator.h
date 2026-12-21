#pragma once

#include <RealityCore/Memory/MemoryStats.h>

#include <cstddef>
#include <memory>

namespace reality::core
{

// Fixed number of equally sized blocks with O(1) allocation and release in any order.
//
// Ownership: owns its memory. Never runs destructors.
// Lifetime: a block is valid until Free or until the pool is destroyed. Destroying a pool with
// live blocks asserts.
// Threads: not synchronized. Callers that share a pool provide the lock.
class PoolAllocator
{
public:
    // blockSize and blockCount must be greater than zero, blockAlignment a power of two.
    // Blocks may be enlarged to hold the free list. Throws std::bad_alloc.
    PoolAllocator(std::size_t blockSize, std::size_t blockAlignment, std::size_t blockCount);
    ~PoolAllocator();

    PoolAllocator(const PoolAllocator&) = delete;
    PoolAllocator& operator=(const PoolAllocator&) = delete;

    // Uninitialized block, or nullptr if the pool is exhausted.
    [[nodiscard]] void* Allocate() noexcept;

    // nullptr is ignored. Asserts if the pointer is not the start of a block of this pool.
    void Free(void* block) noexcept;

    bool Owns(const void* pointer) const noexcept;

    // Effective size of a block, after rounding up.
    std::size_t GetBlockSize() const noexcept { return m_blockSize; }

    const MemoryStats& GetStats() const noexcept { return m_stats; }

private:
    std::unique_ptr<std::byte[]> m_memory;
    std::byte* m_firstBlock = nullptr; // First aligned address inside m_memory.
    std::unique_ptr<bool[]> m_live; // One flag per block, to reject double frees.
    void* m_freeList = nullptr;
    std::size_t m_blockSize = 0;
    MemoryStats m_stats;
};

} // namespace reality::core
