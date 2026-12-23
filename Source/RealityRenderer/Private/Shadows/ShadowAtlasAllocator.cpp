#include "Shadows/ShadowAtlasAllocator.h"

#include <RealityCore/Assert/Assert.h>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <tuple>

namespace reality::renderer
{
namespace
{

bool IsBefore(const ShadowTile& a, const ShadowTile& b) noexcept
{
    return std::tie(a.page, a.top, a.left) < std::tie(b.page, b.top, b.left);
}

void Insert(std::vector<ShadowTile>& tiles, const ShadowTile& tile)
{
    tiles.insert(std::ranges::lower_bound(tiles, tile, IsBefore), tile);
}

std::uint64_t GetArea(std::uint32_t side) noexcept
{
    return std::uint64_t{side} * side;
}

} // namespace

void ShadowAtlasAllocator::Reset(std::uint32_t pageSize, std::uint32_t pageCount, std::uint32_t minSide)
{
    REALITY_ASSERT(std::has_single_bit(pageSize) && std::has_single_bit(minSide) && minSide <= pageSize);
    m_pageSize = pageSize;
    m_pageCount = pageCount;
    m_minSide = minSide;
    m_used = 0;
    m_free.assign(static_cast<std::size_t>(std::countr_zero(pageSize) - std::countr_zero(minSide)) + 1, {});
    for (std::uint32_t page = 0; page < pageCount; ++page)
    {
        m_free.front().push_back({page, 0, 0, pageSize});
    }
}

ShadowTile ShadowAtlasAllocator::Allocate(std::uint32_t side)
{
    REALITY_ASSERT(std::has_single_bit(side) && side >= m_minSide && side <= m_pageSize);
    const auto wanted = static_cast<std::size_t>(std::countr_zero(m_pageSize) - std::countr_zero(side));
    std::size_t level = wanted;
    while (m_free[level].empty())
    {
        if (level == 0)
        {
            return {};
        }
        --level;
    }
    ShadowTile tile = m_free[level].front();
    m_free[level].erase(m_free[level].begin());
    while (level < wanted)
    {
        ++level;
        tile.side /= 2;
        Insert(m_free[level], {tile.page, tile.left + tile.side, tile.top, tile.side});
        Insert(m_free[level], {tile.page, tile.left, tile.top + tile.side, tile.side});
        Insert(m_free[level], {tile.page, tile.left + tile.side, tile.top + tile.side, tile.side});
    }
    m_used += GetArea(side);
    return tile;
}

void ShadowAtlasAllocator::Free(const ShadowTile& tile)
{
    if (tile.IsEmpty())
    {
        return;
    }
    REALITY_ASSERT(m_used >= GetArea(tile.side));
    m_used -= GetArea(tile.side);
    ShadowTile joined = tile;
    auto level = static_cast<std::size_t>(std::countr_zero(m_pageSize) - std::countr_zero(tile.side));
    for (; level > 0; --level)
    {
        std::vector<ShadowTile>& tiles = m_free[level];
        const std::uint32_t mask = ~(2 * joined.side - 1);
        const ShadowTile parent{joined.page, joined.left & mask, joined.top & mask, 2 * joined.side};
        const auto isBuddy = [&](const ShadowTile& other) {
            return other.page == parent.page && (other.left & mask) == parent.left && (other.top & mask) == parent.top;
        };
        REALITY_ASSERT_MSG(std::ranges::find(tiles, joined) == tiles.end(), "A tile of the shadows is freed twice");
        if (std::ranges::count_if(tiles, isBuddy) != 3)
        {
            break;
        }
        std::erase_if(tiles, isBuddy);
        joined = parent;
    }
    Insert(m_free[level], joined);
}

std::uint64_t ShadowAtlasAllocator::GetCapacity() const noexcept
{
    return GetArea(m_pageSize) * m_pageCount;
}

} // namespace reality::renderer
