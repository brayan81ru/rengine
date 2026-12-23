#include "Shadows/ShadowAtlasAllocator.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <random>
#include <vector>

using namespace reality::renderer;

namespace
{

constexpr std::uint32_t kPageSize = 4096;
constexpr std::uint32_t kPages = 2;
constexpr std::uint32_t kMinSide = 128;

} // namespace

TEST_CASE("ShadowAtlasAllocator: random tiles never overlap, and freeing them leaves the pages whole")
{
    ShadowAtlasAllocator allocator;
    allocator.Reset(kPageSize, kPages, kMinSide);
    constexpr std::uint32_t kCells = kPageSize / kMinSide;
    std::vector<std::uint8_t> cells(kPages * kCells * kCells, 0);
    const auto mark = [&](const ShadowTile& tile, std::uint8_t from, std::uint8_t to) {
        bool isRight = tile.left % tile.side == 0 && tile.top % tile.side == 0 && tile.page < kPages
            && tile.left + tile.side <= kPageSize && tile.top + tile.side <= kPageSize;
        for (std::uint32_t y = tile.top / kMinSide; isRight && y < (tile.top + tile.side) / kMinSide; ++y)
        {
            for (std::uint32_t x = tile.left / kMinSide; x < (tile.left + tile.side) / kMinSide; ++x)
            {
                std::uint8_t& cell = cells[(tile.page * kCells + y) * kCells + x];
                isRight = isRight && cell == from;
                cell = to;
            }
        }
        return isRight;
    };
    std::mt19937 random(11);
    std::vector<ShadowTile> tiles;
    std::uint64_t used = 0;
    std::uint32_t wrong = 0;
    std::uint32_t rejected = 0;
    for (int i = 0; i < 100000; ++i)
    {
        if (tiles.empty() || random() % 100 < 52)
        {
            const std::uint32_t side = kMinSide << (random() % 5);
            const ShadowTile tile = allocator.Allocate(side);
            if (tile.IsEmpty())
            {
                ++rejected;
                continue;
            }
            wrong += tile.side == side && mark(tile, 0, 1) ? 0u : 1u;
            used += std::uint64_t{side} * side;
            tiles.push_back(tile);
        }
        else
        {
            const std::size_t index = random() % tiles.size();
            wrong += mark(tiles[index], 1, 0) ? 0u : 1u;
            used -= std::uint64_t{tiles[index].side} * tiles[index].side;
            allocator.Free(tiles[index]);
            tiles[index] = tiles.back();
            tiles.pop_back();
        }
        wrong += allocator.GetUsed() == used ? 0u : 1u;
    }
    CHECK(wrong == 0);
    CHECK(rejected > 100);
    for (const ShadowTile& tile : tiles)
    {
        allocator.Free(tile);
    }
    CHECK(allocator.GetUsed() == 0);
    CHECK(allocator.Allocate(kPageSize) == ShadowTile{0, 0, 0, kPageSize});
    CHECK(allocator.Allocate(kPageSize) == ShadowTile{1, 0, 0, kPageSize});
    CHECK(allocator.Allocate(kMinSide).IsEmpty());
}
