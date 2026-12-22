#include "TransientPlacer.h"

#include <RealityCore/Assert/Assert.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <numeric>

namespace reality::rendercore
{

namespace
{

std::uint64_t AlignUp(std::uint64_t value, std::uint64_t alignment)
{
    const std::uint64_t step = std::max<std::uint64_t>(alignment, 1);
    return (value + step - 1) / step * step;
}

} // namespace

void TransientPlacer::Place(std::span<const TransientBlock> blocks, std::uint64_t heapCapacity,
                            std::vector<RdgResourceType>& heaps, std::span<TransientPlacement> placements)
{
    REALITY_ASSERT(blocks.size() == placements.size());
    const auto byBegin = [](const Range& a, const Range& b) { return a.begin < b.begin; };

    m_order.resize(blocks.size());
    std::iota(m_order.begin(), m_order.end(), 0u);
    std::sort(m_order.begin(), m_order.end(), [&](std::uint32_t a, std::uint32_t b) {
        if (blocks[a].size != blocks[b].size)
        {
            return blocks[a].size > blocks[b].size;
        }
        if (blocks[a].lifetime.firstGroup != blocks[b].lifetime.firstGroup)
        {
            return blocks[a].lifetime.firstGroup < blocks[b].lifetime.firstGroup;
        }
        return a < b;
    });

    for (std::size_t i = 0; i < m_order.size(); ++i)
    {
        const TransientBlock& block = blocks[m_order[i]];
        REALITY_ASSERT(block.size <= heapCapacity);
        TransientPlacement placement;
        bool isPlaced = false;
        for (std::uint32_t heap = 0; heap < heaps.size() && !isPlaced; ++heap)
        {
            if (heaps[heap] != block.type)
            {
                continue;
            }
            // What is taken while the block lives.
            m_ranges.clear();
            for (std::size_t j = 0; j < i; ++j)
            {
                const std::uint32_t other = m_order[j];
                if (placements[other].heap == heap && blocks[other].lifetime.Overlaps(block.lifetime))
                {
                    m_ranges.push_back({placements[other].offset, placements[other].offset + blocks[other].size});
                }
            }
            std::sort(m_ranges.begin(), m_ranges.end(), byBegin);
            std::uint64_t end = 0;
            for (const Range& range : m_ranges)
            {
                if (AlignUp(end, block.alignment) + block.size <= range.begin)
                {
                    break;
                }
                end = std::max(end, range.end);
            }
            const std::uint64_t offset = AlignUp(end, block.alignment);
            if (offset + block.size <= heapCapacity)
            {
                placement = {heap, offset, false};
                isPlaced = true;
            }
        }
        if (!isPlaced)
        {
            placement = {static_cast<std::uint32_t>(heaps.size()), 0, false};
            heaps.push_back(block.type);
        }
        placements[m_order[i]] = placement;
    }

    for (std::size_t i = 0; i < blocks.size(); ++i)
    {
        for (std::size_t j = 0; j < blocks.size() && !placements[i].isReusingMemory; ++j)
        {
            placements[i].isReusingMemory =
                placements[j].heap == placements[i].heap &&
                blocks[j].lifetime.lastGroup < blocks[i].lifetime.firstGroup &&
                placements[j].offset < placements[i].offset + blocks[i].size &&
                placements[i].offset < placements[j].offset + blocks[j].size;
        }
    }

    // The union of the ranges of each heap.
    m_usedBytes = 0;
    for (std::uint32_t heap = 0; heap < heaps.size(); ++heap)
    {
        m_ranges.clear();
        for (std::size_t i = 0; i < blocks.size(); ++i)
        {
            if (placements[i].heap == heap)
            {
                m_ranges.push_back({placements[i].offset, placements[i].offset + blocks[i].size});
            }
        }
        std::sort(m_ranges.begin(), m_ranges.end(), byBegin);
        std::uint64_t end = 0;
        for (const Range& range : m_ranges)
        {
            if (range.end > end)
            {
                m_usedBytes += range.end - std::max(range.begin, end);
                end = range.end;
            }
        }
    }
}

} // namespace reality::rendercore
