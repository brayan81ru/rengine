#include "Transient/TransientPlacer.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

using namespace reality::rendercore;

namespace
{

bool SharesBytes(const TransientBlock& a, const TransientPlacement& placeA, const TransientBlock& b,
                 const TransientPlacement& placeB)
{
    return placeA.heap == placeB.heap && placeA.offset < placeB.offset + b.size &&
           placeB.offset < placeA.offset + a.size;
}

} // namespace

TEST_CASE("Blocks with random lifetimes never share bytes while both live")
{
    std::mt19937 random(1234);
    TransientPlacer placer;
    for (int round = 0; round < 200; ++round)
    {
        CAPTURE(round);
        constexpr std::uint64_t kCapacity = 4096;
        std::vector<TransientBlock> blocks(1 + random() % 24);
        for (TransientBlock& block : blocks)
        {
            const auto first = static_cast<std::uint32_t>(random() % 10);
            block.size = 1 + random() % 1500;
            block.alignment = std::uint64_t{1} << (random() % 9);
            block.lifetime = {first, first + static_cast<std::uint32_t>(random() % 4)};
            block.type = random() % 2 == 0 ? RdgResourceType::Texture : RdgResourceType::Buffer;
        }
        std::vector<RdgResourceType> heaps;
        std::vector<TransientPlacement> places(blocks.size());
        placer.Place(blocks, kCapacity, heaps, places);

        std::uint64_t total = 0;
        for (std::size_t i = 0; i < blocks.size(); ++i)
        {
            total += blocks[i].size;
            REQUIRE(places[i].heap < heaps.size());
            CHECK(heaps[places[i].heap] == blocks[i].type);
            CHECK(places[i].offset % blocks[i].alignment == 0);
            CHECK(places[i].offset + blocks[i].size <= kCapacity);
            bool reuses = false;
            for (std::size_t j = 0; j < blocks.size(); ++j)
            {
                if (i == j || !SharesBytes(blocks[i], places[i], blocks[j], places[j]))
                {
                    continue;
                }
                CHECK_FALSE(blocks[i].lifetime.Overlaps(blocks[j].lifetime));
                reuses = reuses || blocks[j].lifetime.lastGroup < blocks[i].lifetime.firstGroup;
            }
            CHECK(places[i].isReusingMemory == reuses);
        }
        CHECK(placer.GetUsedBytes() <= total);

        // The same blocks in the heaps that are already there: the same places, and no new heap.
        const std::size_t heapCount = heaps.size();
        std::vector<TransientPlacement> again(blocks.size());
        placer.Place(blocks, kCapacity, heaps, again);
        CHECK(heaps.size() == heapCount);
        for (std::size_t i = 0; i < blocks.size(); ++i)
        {
            CHECK(again[i].heap == places[i].heap);
            CHECK(again[i].offset == places[i].offset);
        }
    }
}
