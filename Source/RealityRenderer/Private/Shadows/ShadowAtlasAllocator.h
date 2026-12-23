#pragma once

#include "Shadows/ShadowTile.h"

#include <cstdint>
#include <vector>

namespace reality::renderer
{

// Which part of the pages of ShadowAtlas each tile has. A binary buddy allocator in two dimensions: a square that is free is
// divided in four until it has the size, and four free ones that were one are joined again. Tiles never move while they are
// used, so their maps stay valid.
//
// A tile is always found if one of its size, or larger, is free; with smaller free ones only, it is not: LocalShadowCache
// then asks for half of the side.
// Source: Knowlton, "A Fast Storage Allocator", Communications of the ACM 8(10), 1965, for the buddies.
//
// Only the CPU. The result depends only on the calls: the same ones give the same tiles.
//
// Ownership: LocalShadowCache. Threads: the Render Thread.
class ShadowAtlasAllocator
{
public:
    // Everything free. pageSize and minSide: powers of two, with minSide <= pageSize (asserted).
    void Reset(std::uint32_t pageSize, std::uint32_t pageCount, std::uint32_t minSide);

    // side: a power of two from minSide to pageSize (asserted). The tile is empty if there is no room. It takes the smallest
    // free square that is enough, and of those the first one by page, top and left.
    ShadowTile Allocate(std::uint32_t side);

    // A tile of Allocate that has not been freed (asserted). Nothing with an empty one.
    void Free(const ShadowTile& tile);

    // Texels.
    std::uint64_t GetCapacity() const noexcept;
    std::uint64_t GetUsed() const noexcept { return m_used; }

private:
    std::uint32_t m_pageSize = 0;
    std::uint32_t m_pageCount = 0;
    std::uint32_t m_minSide = 0;
    std::uint64_t m_used = 0;
    std::vector<std::vector<ShadowTile>> m_free; // By size, from pageSize down. In the order of Allocate.
};

} // namespace reality::renderer
