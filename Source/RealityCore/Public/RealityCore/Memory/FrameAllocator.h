#pragma once

#include <RealityCore/Memory/LinearAllocator.h>
#include <RealityCore/Memory/MemoryStats.h>

#include <cstddef>
#include <memory>
#include <vector>

namespace reality::core
{

// Ring of linear allocators for data that lives for a fixed number of frames.
//
// Ownership: owns every block. Never runs destructors.
// Lifetime: a pointer is valid until BeginFrame has been called frameCount times after it was
// allocated. With frameCount = 2, data of frame N dies when frame N + 2 begins.
// Threads: not synchronized. The producer thread allocates and calls BeginFrame. A consumer
// thread may read a frame's data as long as the producer waits for it to finish that frame before
// the BeginFrame that recycles it.
class FrameAllocator
{
public:
    // Both arguments must be greater than zero. Throws std::bad_alloc.
    FrameAllocator(std::size_t capacityPerFrame, std::size_t frameCount);

    FrameAllocator(const FrameAllocator&) = delete;
    FrameAllocator& operator=(const FrameAllocator&) = delete;

    // Moves on to the oldest block and resets it. Optional before the first allocation.
    void BeginFrame() noexcept;

    // Same contract as LinearAllocator::Allocate.
    [[nodiscard]] void* Allocate(std::size_t size, std::size_t alignment = alignof(std::max_align_t)) noexcept;

    // Statistics of the current frame's block only. Each block keeps its own peak and failure count,
    // so to size capacityPerFrame read them every frame, just before BeginFrame, and keep the
    // highest peak.
    const MemoryStats& GetStats() const noexcept;

private:
    std::vector<std::unique_ptr<LinearAllocator>> m_frames;
    std::size_t m_current = 0;
};

} // namespace reality::core
