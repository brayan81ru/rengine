#pragma once

#include <RealityCore/Memory/MemoryStats.h>

#include <cstddef>
#include <memory>

namespace reality::core
{

// Bump allocator over one fixed block. Everything is released at once by Reset.
//
// Ownership: owns its block. It never runs destructors: destroy non-trivial objects yourself.
// Lifetime: a pointer is valid until Reset or until the allocator is destroyed.
// Threads: not synchronized. One thread allocates and resets; others may read the memory after
// an external handoff.
class LinearAllocator
{
public:
    // capacity must be greater than zero. Throws std::bad_alloc if the block cannot be obtained.
    explicit LinearAllocator(std::size_t capacity);

    LinearAllocator(const LinearAllocator&) = delete;
    LinearAllocator& operator=(const LinearAllocator&) = delete;

    // Uninitialized memory, or nullptr if it does not fit; a failure changes only the statistics.
    // size must be greater than zero and alignment a power of two of any magnitude.
    [[nodiscard]] void* Allocate(std::size_t size, std::size_t alignment = alignof(std::max_align_t)) noexcept;

    void Reset() noexcept;

    bool Owns(const void* pointer) const noexcept;

    const MemoryStats& GetStats() const noexcept { return m_stats; }

private:
    std::unique_ptr<std::byte[]> m_memory;
    MemoryStats m_stats; // m_usedBytes is also the bump offset.
};

} // namespace reality::core
