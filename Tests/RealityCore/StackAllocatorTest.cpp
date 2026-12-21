#include <RealityCore/Memory/StackAllocator.h>

#include "AllocationCounter.h"
#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <cstdint>

using namespace reality::core;

TEST_CASE("StackAllocator: rolling back to a marker reuses the memory above it")
{
    StackAllocator allocator(256);
    const std::size_t heapAllocations = AllocationCounter::GetCount();
    const StackAllocator::Marker empty;
    REQUIRE(allocator.Allocate(32) != nullptr);
    const std::size_t usedBelow = allocator.GetStats().m_usedBytes;
    const StackAllocator::Marker marker = allocator.GetMarker();

    void* const above = allocator.Allocate(64, 64);
    REQUIRE(above != nullptr);
    CHECK(reinterpret_cast<std::uintptr_t>(above) % 64 == 0);
    CHECK(allocator.Owns(above));
    const std::size_t peak = allocator.GetStats().m_usedBytes;

    allocator.FreeToMarker(marker);
    CHECK(allocator.GetStats().m_usedBytes == usedBelow);
    CHECK(allocator.GetStats().m_allocationCount == 1u);
    CHECK(allocator.GetStats().m_peakBytes == peak);
    CHECK(allocator.Allocate(64, 64) == above);

    allocator.FreeToMarker(empty);
    CHECK(allocator.GetStats().m_usedBytes == 0u);
    CHECK(allocator.GetStats().m_allocationCount == 0u);
    CHECK(AllocationCounter::GetCount() == heapAllocations);
}

TEST_CASE("StackAllocator: exhaustion returns nullptr")
{
    StackAllocator allocator(64);
    REQUIRE(allocator.Allocate(48, 1) != nullptr);
    CHECK(allocator.Allocate(17, 1) == nullptr);
    CHECK(allocator.GetStats().m_usedBytes == 48u);
    CHECK(allocator.GetStats().m_failedAllocationCount == 1u);
    CHECK(allocator.Allocate(16, 1) != nullptr);
}

#if !REALITY_SHIPPING
TEST_CASE("StackAllocator: a marker above the top asserts and changes nothing")
{
    StackAllocator allocator(64);
    REQUIRE(allocator.Allocate(16, 1) != nullptr);
    const StackAllocator::Marker high = allocator.GetMarker();
    allocator.FreeToMarker(StackAllocator::Marker{});

    const ScopedAssertRecorder asserts;
    allocator.FreeToMarker(high);
    CHECK(asserts.GetCount() == 1u);
    CHECK(allocator.GetStats().m_usedBytes == 0u);
}
#endif
