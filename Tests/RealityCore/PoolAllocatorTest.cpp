#include <RealityCore/Memory/PoolAllocator.h>

#include "AllocationCounter.h"
#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>

using namespace reality::core;

TEST_CASE("PoolAllocator: every block is aligned, disjoint and fully writable")
{
    for (std::size_t alignment = 1; alignment <= 4096; alignment <<= 1)
    {
        PoolAllocator pool(24, alignment, 4);
        const std::size_t size = pool.GetBlockSize();
        CHECK(size >= 24u);
        CHECK(size % alignment == 0);

        std::array<std::byte*, 4> blocks{};
        for (std::size_t i = 0; i < blocks.size(); ++i)
        {
            blocks[i] = static_cast<std::byte*>(pool.Allocate());
            REQUIRE(blocks[i] != nullptr);
            CHECK(reinterpret_cast<std::uintptr_t>(blocks[i]) % alignment == 0);
            std::memset(blocks[i], static_cast<int>(i), size);
        }
        for (std::size_t i = 0; i < blocks.size(); ++i)
        {
            CHECK(blocks[i][0] == static_cast<std::byte>(i));
            CHECK(blocks[i][size - 1] == static_cast<std::byte>(i));
            pool.Free(blocks[i]);
        }
    }
}

TEST_CASE("PoolAllocator: exhaustion, release in any order and reuse without heap use")
{
    PoolAllocator pool(1, 1, 3);
    CHECK(pool.GetBlockSize() == sizeof(void*)); // Enlarged to hold the free list.
    const std::size_t size = pool.GetBlockSize();
    const std::size_t heapAllocations = AllocationCounter::GetCount();

    void* const a = pool.Allocate();
    void* const b = pool.Allocate();
    void* const c = pool.Allocate();
    REQUIRE(c != nullptr);
    CHECK(pool.Allocate() == nullptr);
    CHECK(pool.GetStats().m_failedAllocationCount == 1u);
    CHECK(pool.GetStats().m_capacityBytes == 3 * size);
    CHECK(pool.GetStats().m_usedBytes == 3 * size);
    CHECK(pool.GetStats().m_allocationCount == 3u);

    pool.Free(b);
    pool.Free(nullptr);
    CHECK(pool.GetStats().m_usedBytes == 2 * size);
    CHECK(pool.Allocate() == b);

    pool.Free(a);
    pool.Free(c);
    pool.Free(b);
    CHECK(pool.GetStats().m_usedBytes == 0u);
    CHECK(pool.GetStats().m_allocationCount == 0u);
    CHECK(pool.GetStats().m_peakBytes == 3 * size);
    for (int i = 0; i < 3; ++i)
    {
        void* const block = pool.Allocate();
        CHECK((block == a || block == b || block == c));
    }
    CHECK(pool.Allocate() == nullptr);
    pool.Free(a);
    pool.Free(b);
    pool.Free(c);
    CHECK(AllocationCounter::GetCount() == heapAllocations);
}

TEST_CASE("PoolAllocator: sizes that overflow throw std::bad_alloc")
{
    constexpr std::size_t maxSize = std::numeric_limits<std::size_t>::max();
    CHECK_THROWS_AS((PoolAllocator{maxSize, 16, 1}), std::bad_alloc);
    CHECK_THROWS_AS((PoolAllocator{16, 16, maxSize / 8}), std::bad_alloc);
    CHECK_THROWS_AS((PoolAllocator{maxSize / 2 + 1, 1, 2}), std::bad_alloc);
}

#if !REALITY_SHIPPING
TEST_CASE("PoolAllocator: foreign, interior and double frees assert and change nothing")
{
    PoolAllocator pool(32, 16, 2);
    std::byte* const a = static_cast<std::byte*>(pool.Allocate());
    void* const b = pool.Allocate();
    int outside = 0;

    const ScopedAssertRecorder asserts;
    pool.Free(&outside);
    pool.Free(a + 1);
    CHECK(asserts.GetCount() == 2u);
    CHECK(pool.GetStats().m_allocationCount == 2u);

    pool.Free(a);
    pool.Free(a);
    CHECK(asserts.GetCount() == 3u);
    CHECK(pool.GetStats().m_allocationCount == 1u);
    // The free list is intact: a is handed out once, then the pool is exhausted.
    CHECK(pool.Allocate() == a);
    CHECK(pool.Allocate() == nullptr);
    pool.Free(a);
    pool.Free(b);
}

TEST_CASE("PoolAllocator: destroying a pool with live blocks asserts")
{
    const ScopedAssertRecorder asserts;
    {
        PoolAllocator pool(8, 8, 1);
        REQUIRE(pool.Allocate() != nullptr);
    }
    CHECK(asserts.GetCount() == 1u);
}
#endif
