#pragma once

#include "TransientBlock.h"
#include "TransientPlacement.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reality::rendercore
{

// Chooses heap and offset for blocks, so that only those with separate lifetimes share bytes. Only CPU.
//
// Greedy by size, each block at the lowest free offset of the first heap where it fits: the "offline
// approximation by size" of Pisarchyk and Lee, "Efficient Memory Management for Deep Neural Net
// Inference", 2020. The result depends only on the arguments, so a repeated graph lands in the same places.
//
// Ownership: whoever places. Reuse it, so that its working memory is kept.
// Threads: one at a time.
class TransientPlacer
{
public:
    // heaps: the type of the contents of each heap, all of the same capacity. The ones that are missing are
    // appended. Textures and buffers never share a heap. placements: one for each block (asserted).
    void Place(std::span<const TransientBlock> blocks, std::uint64_t heapCapacity,
               std::vector<RdgResourceType>& heaps, std::span<TransientPlacement> placements);

    // Bytes of all the heaps that some block of the last Place uses, counted once.
    std::uint64_t GetUsedBytes() const noexcept { return m_usedBytes; }

private:
    struct Range
    {
        std::uint64_t begin = 0;
        std::uint64_t end = 0;
    };

    std::vector<std::uint32_t> m_order;
    std::vector<Range> m_ranges;
    std::uint64_t m_usedBytes = 0;
};

} // namespace reality::rendercore
