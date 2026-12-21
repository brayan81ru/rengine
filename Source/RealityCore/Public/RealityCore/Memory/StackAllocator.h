#pragma once

#include <RealityCore/Memory/MemoryStats.h>

#include <cstddef>
#include <memory>

namespace reality::core
{

// Bump allocator that can be rolled back to a marker, in LIFO order.
//
// Ownership: owns its block. Never runs destructors.
// Lifetime: a pointer is valid until FreeToMarker with a marker taken before it was allocated.
// Threads: not synchronized; used by one thread at a time.
class StackAllocator
{
public:
    // Opaque position in the stack. A default one is the empty stack.
    // Only valid for the allocator that returned it, and until that allocator is rolled back
    // below it.
    class Marker
    {
    private:
        friend class StackAllocator;

        std::size_t m_usedBytes = 0;
        std::size_t m_allocationCount = 0;
    };

    // capacity must be greater than zero. Throws std::bad_alloc.
    explicit StackAllocator(std::size_t capacity);

    StackAllocator(const StackAllocator&) = delete;
    StackAllocator& operator=(const StackAllocator&) = delete;

    // Same contract as LinearAllocator::Allocate.
    [[nodiscard]] void* Allocate(std::size_t size, std::size_t alignment = alignof(std::max_align_t)) noexcept;

    Marker GetMarker() const noexcept;

    // Releases everything allocated after the marker. Asserts if the marker is above the top.
    void FreeToMarker(const Marker& marker) noexcept;

    bool Owns(const void* pointer) const noexcept;

    const MemoryStats& GetStats() const noexcept { return m_stats; }

private:
    std::unique_ptr<std::byte[]> m_memory;
    MemoryStats m_stats; // m_usedBytes is also the top of the stack.
};

} // namespace reality::core
