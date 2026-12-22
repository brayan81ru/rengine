#include "../../RealityCore/ScopedAssertRecorder.h"

#include <RealityRHI/Bindless/BindlessIndexAllocator.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <set>
#include <vector>

using namespace reality::rhi;

namespace
{

constexpr std::uint32_t kInvalid = BindlessIndexAllocator::kInvalidIndex;
constexpr std::uint64_t kDelay = 1 + FramesInFlight::kMaxCount;

std::vector<std::uint32_t> Sorted(std::span<const std::uint32_t> indices)
{
    std::vector<std::uint32_t> result(indices.begin(), indices.end());
    std::sort(result.begin(), result.end());
    return result;
}

} // namespace

TEST_CASE("BindlessIndexAllocator: indices are unique, never 0, and run out at capacity - 1")
{
    BindlessIndexAllocator allocator(100);
    CHECK(allocator.GetCapacity() == 100);
    std::set<std::uint32_t> indices;
    for (int i = 0; i < 99; ++i)
    {
        const std::uint32_t index = allocator.Allocate();
        CHECK(index != kInvalid);
        CHECK(index < 100);
        CHECK(indices.insert(index).second);
    }
    CHECK(allocator.Allocate() == kInvalid);
    CHECK(allocator.Allocate() == kInvalid);

    BindlessIndexAllocator empty(1);
    CHECK(empty.Allocate() == kInvalid);
    BindlessIndexAllocator none(0);
    CHECK(none.Allocate() == kInvalid);
}

TEST_CASE("BindlessIndexAllocator: an index released in frame N returns in N + 4, not before")
{
    static_assert(kDelay == 4);
    BindlessIndexAllocator allocator(2);
    const std::uint32_t index = allocator.Allocate();
    constexpr std::uint64_t kFrame = 10;
    CHECK(allocator.BeginFrame(kFrame).empty());
    allocator.Release(index);
    CHECK(allocator.Allocate() == kInvalid);
    for (std::uint64_t frame = kFrame; frame < kFrame + kDelay; ++frame)
    {
        CAPTURE(frame);
        CHECK(allocator.BeginFrame(frame).empty());
        CHECK(allocator.Allocate() == kInvalid);
    }
    CHECK(Sorted(allocator.BeginFrame(kFrame + kDelay)) == std::vector<std::uint32_t>{index});
    CHECK(allocator.Allocate() == index);
    CHECK(allocator.BeginFrame(kFrame + kDelay + 1).empty());
}

TEST_CASE("BindlessIndexAllocator: releases before the first frame count from 0")
{
    BindlessIndexAllocator allocator(2);
    const std::uint32_t index = allocator.Allocate();
    allocator.Release(index);
    CHECK(allocator.BeginFrame(1).empty());
    CHECK(allocator.BeginFrame(kDelay - 1).empty());
    CHECK(allocator.Allocate() == kInvalid);
    CHECK(allocator.BeginFrame(kDelay).size() == 1);
    CHECK(allocator.Allocate() == index);
}

TEST_CASE("BindlessIndexAllocator: skipped frame numbers free all that is due")
{
    BindlessIndexAllocator allocator(8);
    const std::uint32_t a = allocator.Allocate();
    const std::uint32_t b = allocator.Allocate();
    const std::uint32_t c = allocator.Allocate();
    allocator.BeginFrame(1);
    allocator.Release(a);
    allocator.BeginFrame(2);
    allocator.Release(b);
    allocator.BeginFrame(3);
    allocator.Release(c);
    CHECK(Sorted(allocator.BeginFrame(6)) == Sorted(std::vector<std::uint32_t>{a, b}));
    CHECK(Sorted(allocator.BeginFrame(100)) == std::vector<std::uint32_t>{c});
    CHECK(allocator.BeginFrame(200).empty());
    std::set<std::uint32_t> indices;
    for (std::uint32_t index = allocator.Allocate(); index != kInvalid; index = allocator.Allocate())
    {
        CHECK(indices.insert(index).second);
    }
    CHECK(indices.size() == 7);
}

#if !REALITY_SHIPPING
TEST_CASE("BindlessIndexAllocator: programming errors assert and change nothing")
{
    const ScopedAssertRecorder asserts;
    BindlessIndexAllocator allocator(3);
    const std::uint32_t index = allocator.Allocate();

    allocator.Release(kInvalid);
    CHECK(asserts.GetCount() == 1);
    allocator.Release(2); // Never given.
    CHECK(asserts.GetCount() == 2);
    allocator.Release(1000);
    CHECK(asserts.GetCount() == 3);

    allocator.Release(index);
    CHECK(asserts.GetCount() == 3);
    allocator.Release(index);
    CHECK(asserts.GetCount() == 4);

    CHECK(allocator.BeginFrame(kDelay).size() == 1);
    CHECK(allocator.BeginFrame(kDelay - 1).empty()); // Decreasing.
    CHECK(asserts.GetCount() == 5);

    // Only the two indices of the table, once each.
    std::set<std::uint32_t> indices;
    for (std::uint32_t next = allocator.Allocate(); next != kInvalid; next = allocator.Allocate())
    {
        CHECK(indices.insert(next).second);
    }
    CHECK(indices == std::set<std::uint32_t>{1, 2});
}
#endif
