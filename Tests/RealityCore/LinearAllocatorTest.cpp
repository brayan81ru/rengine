#include <RealityCore/Memory/LinearAllocator.h>

#include "AllocationCounter.h"
#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <cstring>
#include <limits>
#include <new>

using namespace reality::core;

namespace
{

bool IsAligned(const void* pointer, std::size_t alignment)
{
    return reinterpret_cast<std::uintptr_t>(pointer) % alignment == 0;
}

} // namespace

TEST_CASE("LinearAllocator: addresses honor every alignment, also above the block's own")
{
    LinearAllocator allocator(std::size_t{4} << 20);
    for (std::size_t alignment = 1; alignment <= (std::size_t{1} << 20); alignment <<= 1)
    {
        REQUIRE(allocator.Allocate(1, 1) != nullptr); // Leaves the top misaligned.
        void* const memory = allocator.Allocate(3, alignment);
        REQUIRE(memory != nullptr);
        CHECK(IsAligned(memory, alignment));
        std::memset(memory, 0xAB, 3);
        CHECK(allocator.Owns(memory));
        allocator.Reset();
    }
}

TEST_CASE("LinearAllocator: exhaustion returns nullptr and only counts the failure")
{
    LinearAllocator allocator(64);
    REQUIRE(allocator.Allocate(64, 1) != nullptr);
    const MemoryStats before = allocator.GetStats();
    CHECK(before.m_usedBytes == 64u);
    CHECK(before.m_allocationCount == 1u);

    CHECK(allocator.Allocate(1, 1) == nullptr);
    CHECK(allocator.GetStats().m_usedBytes == before.m_usedBytes);
    CHECK(allocator.GetStats().m_peakBytes == before.m_peakBytes);
    CHECK(allocator.GetStats().m_allocationCount == before.m_allocationCount);
    CHECK(allocator.GetStats().m_failedAllocationCount == 1u);
}

TEST_CASE("LinearAllocator: huge sizes and alignments do not overflow")
{
    constexpr std::size_t maxSize = std::numeric_limits<std::size_t>::max();
    constexpr std::size_t maxAlignment = maxSize / 2 + 1;
    LinearAllocator allocator(64);
    REQUIRE(allocator.Allocate(1, 1) != nullptr);

    CHECK(allocator.Allocate(maxSize, 1) == nullptr);
    CHECK(allocator.Allocate(maxSize - 2, 16) == nullptr);
    CHECK(allocator.Allocate(1, maxAlignment) == nullptr);
    CHECK(allocator.GetStats().m_usedBytes == 1u);
    CHECK(allocator.GetStats().m_failedAllocationCount == 3u);
}

TEST_CASE("LinearAllocator: Reset reuses the memory, keeps the peak and never allocates")
{
    LinearAllocator allocator(256);
    const std::size_t heapAllocations = AllocationCounter::GetCount();
    void* const first = allocator.Allocate(100);
    CHECK(allocator.Allocate(100) != nullptr);
    const std::size_t peak = allocator.GetStats().m_usedBytes;

    allocator.Reset();
    CHECK(allocator.GetStats().m_usedBytes == 0u);
    CHECK(allocator.GetStats().m_allocationCount == 0u);
    CHECK(allocator.GetStats().m_peakBytes == peak);
    CHECK(allocator.GetStats().m_capacityBytes == 256u);
    CHECK(allocator.Allocate(100) == first);
    CHECK(AllocationCounter::GetCount() == heapAllocations);
}

TEST_CASE("LinearAllocator: ownership and invalid requests")
{
    LinearAllocator allocator(32);
    int outside = 0;
    CHECK_FALSE(allocator.Owns(&outside));
    CHECK_FALSE(allocator.Owns(nullptr));

#if !REALITY_SHIPPING
    const ScopedAssertRecorder asserts;
    CHECK(allocator.Allocate(0) == nullptr);
    CHECK(allocator.Allocate(8, 3) == nullptr);
    CHECK(allocator.Allocate(8, 0) == nullptr);
    CHECK(asserts.GetCount() == 3u);
    CHECK(allocator.GetStats().m_failedAllocationCount == 0u);
#endif
}

TEST_CASE("LinearAllocator: an unobtainable block throws std::bad_alloc")
{
    AllocationCounter::FailAllocationsLargerThan(1024);
    bool threw = false;
    try
    {
        const LinearAllocator allocator(4096);
    }
    catch (const std::bad_alloc&)
    {
        threw = true;
    }
    AllocationCounter::FailAllocationsLargerThan(0);
    CHECK(threw);
}
