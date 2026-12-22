#include "GpuScene/RangeAllocator.h"

#include "../RealityCore/ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <random>
#include <utility>
#include <vector>

using namespace reality::renderer;

TEST_CASE("RangeAllocator: the first range that fits, and neighbors become one")
{
    RangeAllocator ranges(10);
    CHECK(ranges.GetEnd() == 0);
    CHECK(ranges.Allocate(3) == 0u);
    CHECK(ranges.Allocate(3) == 3u);
    CHECK(ranges.Allocate(4) == 6u);
    CHECK_FALSE(ranges.Allocate(1).has_value());
    CHECK(ranges.GetUsedCount() == 10);
    CHECK(ranges.GetEnd() == 10);

    ranges.Free(0, 3);
    ranges.Free(6, 4);
    CHECK(ranges.GetEnd() == 6);
    CHECK_FALSE(ranges.Allocate(5).has_value());
    CHECK(ranges.Allocate(4) == 6u);
    CHECK(ranges.Allocate(1) == 0u);
    ranges.Free(3, 3); // With the free one before it.
    CHECK(ranges.Allocate(5) == 1u);
    ranges.Free(1, 5);
    ranges.Free(6, 4);
    ranges.Free(0, 1); // Joins both sides.
    CHECK(ranges.GetUsedCount() == 0);
    CHECK(ranges.Allocate(10) == 0u);
}

TEST_CASE("RangeAllocator: growing adds elements at the end")
{
    RangeAllocator ranges(4);
    CHECK(ranges.Allocate(2) == 0u);
    CHECK_FALSE(ranges.Allocate(5).has_value());
    ranges.Grow(8);
    CHECK(ranges.GetCapacity() == 8);
    CHECK(ranges.GetEnd() == 2);
    CHECK(ranges.Allocate(5) == 2u);
    CHECK(ranges.Allocate(1) == 7u);
    ranges.Grow(9); // Without a free range at the end.
    CHECK(ranges.GetEnd() == 8);
    CHECK(ranges.Allocate(1) == 8u);
    ranges.Grow(9);
    CHECK_FALSE(ranges.Allocate(1).has_value());
}

TEST_CASE("RangeAllocator: a range that is not allocated is not freed")
{
    RangeAllocator ranges(8);
    REQUIRE(ranges.Allocate(4) == 0u);
    ranges.Free(0, 2);
    const ScopedAssertRecorder asserts;
    ranges.Free(0, 2);
    ranges.Free(1, 2);
    ranges.Free(3, 2);
    ranges.Free(5, 1);
    ranges.Free(7, 9);
    CHECK(asserts.GetCount() == 5);
    CHECK(ranges.GetUsedCount() == 2);
    CHECK(ranges.Allocate(2) == 0u);
}

TEST_CASE("RangeAllocator: against a table of elements")
{
    std::mt19937 random(7);
    RangeAllocator ranges(16);
    std::vector<bool> isUsed(16);
    std::vector<std::pair<std::uint32_t, std::uint32_t>> used;
    const auto findFirst = [&](std::uint32_t count) -> std::optional<std::uint32_t> {
        for (std::uint32_t first = 0; first + count <= isUsed.size(); ++first)
        {
            const auto begin = isUsed.begin() + first;
            if (std::none_of(begin, begin + count, [](bool value) { return value; }))
            {
                return first;
            }
        }
        return std::nullopt;
    };
    const auto set = [&](std::uint32_t first, std::uint32_t count, bool value) {
        std::fill_n(isUsed.begin() + first, count, value);
    };
    std::uint32_t wrong = 0;
    for (int step = 0; step < 20000; ++step)
    {
        if (random() % 2 == 0 || used.empty())
        {
            const std::uint32_t count = random() % 9 + 1;
            const std::optional<std::uint32_t> expected = findFirst(count);
            const std::optional<std::uint32_t> first = ranges.Allocate(count);
            wrong += first != expected ? 1u : 0u;
            if (first)
            {
                set(*first, count, true);
                used.emplace_back(*first, count);
            }
            else if (isUsed.size() < 512)
            {
                isUsed.resize(isUsed.size() + random() % 40);
                ranges.Grow(static_cast<std::uint32_t>(isUsed.size()));
            }
        }
        else
        {
            const std::size_t index = random() % used.size();
            ranges.Free(used[index].first, used[index].second);
            set(used[index].first, used[index].second, false);
            used[index] = used.back();
            used.pop_back();
        }
        const auto last = std::find(isUsed.rbegin(), isUsed.rend(), true);
        wrong += ranges.GetEnd() != static_cast<std::uint32_t>(isUsed.rend() - last) ? 1u : 0u;
        wrong += ranges.GetUsedCount() != static_cast<std::uint32_t>(std::ranges::count(isUsed, true)) ? 1u : 0u;
    }
    CHECK(wrong == 0);
}
