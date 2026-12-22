#pragma once

#include <cstdint>
#include <deque>
#include <span>
#include <vector>

namespace reality::rhi
{

// Gives the indices of one bindless table, and delays reusing the released ones until the GPU cannot be
// reading them. Only the bookkeeping: it does not touch the GPU. The rest of the engine uses
// BindlessTables.
//
// Threads: one at a time.
class BindlessIndexAllocator
{
public:
    // Never given: see BindlessTextureIndex::Invalid.
    static constexpr std::uint32_t kInvalidIndex = 0;

    // Gives indices in [1, capacity).
    explicit BindlessIndexAllocator(std::uint32_t capacity);

    // kInvalidIndex if none is free. Those released but not yet reusable are not free.
    std::uint32_t Allocate();

    // The index must be allocated and not released yet (asserted; otherwise ignored).
    void Release(std::uint32_t index);

    // Starts a frame, with the number that FramesInFlight gives after its Begin. The numbers must not
    // decrease (asserted).
    //
    // Makes reusable, and returns, the indices that the GPU can no longer be reading. The span is valid
    // until the next call to BeginFrame.
    //
    // An index released after BeginFrame(N) and before the next one is returned by the first
    // BeginFrame(M) with M >= N + 1 + FramesInFlight::kMaxCount; before the first BeginFrame, N is 0. The
    // extra frame is because what is submitted between the End of N and the next Begin belongs to
    // N + 1. FramesInFlight::Begin(M) has waited at least for the frame M - kMaxCount, whatever
    // r.FramesInFlight is.
    std::span<const std::uint32_t> BeginFrame(std::uint64_t frameNumber);

    std::uint32_t GetCapacity() const noexcept { return m_capacity; }

private:
    struct Released
    {
        std::uint32_t index = kInvalidIndex;
        std::uint64_t reusableFrame = 0;
    };

    std::uint32_t m_capacity;
    std::uint32_t m_nextUnused = kInvalidIndex + 1; // From here on, no index was ever given.
    std::uint64_t m_frameNumber = 0;
    std::vector<std::uint32_t> m_free;
    std::deque<Released> m_released;       // In order of reusableFrame.
    std::vector<std::uint32_t> m_reusable; // What the last BeginFrame returned.
    std::vector<bool> m_isAllocated;       // By index, up to m_nextUnused.
};

} // namespace reality::rhi
