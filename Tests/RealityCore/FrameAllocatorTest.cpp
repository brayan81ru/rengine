#include <RealityCore/Memory/FrameAllocator.h>

#include "AllocationCounter.h"

#include <doctest/doctest.h>

#include <cstdint>

using namespace reality::core;

TEST_CASE("FrameAllocator: data survives frameCount - 1 frames and its block is then reused")
{
    FrameAllocator allocator(128, 3);
    int* const first = static_cast<int*>(allocator.Allocate(sizeof(int), alignof(int)));
    REQUIRE(first != nullptr);
    *first = 41;

    for (int frame = 1; frame < 3; ++frame)
    {
        allocator.BeginFrame();
        void* const other = allocator.Allocate(sizeof(int), alignof(int));
        CHECK(other != first);
        CHECK(*first == 41);
    }
    allocator.BeginFrame();
    CHECK(allocator.GetStats().m_usedBytes == 0u);
    CHECK(allocator.Allocate(sizeof(int), alignof(int)) == first);
}

TEST_CASE("FrameAllocator: capacity and alignment apply to each frame")
{
    FrameAllocator allocator(512, 2);
    void* const aligned = allocator.Allocate(8, 128);
    REQUIRE(aligned != nullptr);
    CHECK(reinterpret_cast<std::uintptr_t>(aligned) % 128 == 0);
    CHECK(allocator.Allocate(512) == nullptr);
    CHECK(allocator.GetStats().m_failedAllocationCount == 1u);

    allocator.BeginFrame();
    CHECK(allocator.GetStats().m_failedAllocationCount == 0u);
    CHECK(allocator.Allocate(512, 1) != nullptr);
}

TEST_CASE("FrameAllocator: per frame work does not touch the heap")
{
    FrameAllocator allocator(1024, 2);
    const std::size_t heapAllocations = AllocationCounter::GetCount();
    for (int frame = 0; frame < 100; ++frame)
    {
        allocator.BeginFrame();
        CHECK(allocator.Allocate(64) != nullptr);
    }
    CHECK(AllocationCounter::GetCount() == heapAllocations);
}
