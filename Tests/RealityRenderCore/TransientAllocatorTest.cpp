#include "FakeTransientBackend.h"

#include "Transient/TransientAllocator.h"
#include "Transient/TransientSettings.h"

#include "../RealityCore/AllocationCounter.h"

#include <RealityRenderCore/RDG/RdgResource.h>
#include <RealityRenderCore/Transient/TransientRequest.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <vector>

using namespace reality::rendercore;

namespace
{

// A transient texture of the fake backend, where width is its size in bytes.
RdgResource Texture(std::uint32_t size, nvrhi::Format format = nvrhi::Format::RGBA8_UNORM)
{
    RdgResource resource;
    resource.name = "Texture";
    resource.texture.width = size;
    resource.texture.format = format;
    return resource;
}

RdgResource Buffer(std::uint64_t size)
{
    RdgResource resource;
    resource.name = "Buffer";
    resource.type = RdgResourceType::Buffer;
    resource.buffer.byteSize = size;
    return resource;
}

struct Fixture
{
    FakeTransientBackend backend;
    TransientAllocator allocator{backend};
    TransientSettings settings{true, 1000, 2};
    std::vector<RdgResource> resources;
    std::vector<TransientRequest> requests;
    std::vector<TransientResource> results;

    void Add(const RdgResource& resource, std::uint32_t first, std::uint32_t last)
    {
        resources.push_back(resource);
        requests.push_back({nullptr, {first, last}});
    }

    bool Acquire()
    {
        for (std::size_t i = 0; i < resources.size(); ++i)
        {
            requests[i].resource = &resources[i];
        }
        results.assign(requests.size(), {});
        return allocator.Acquire(requests, results, settings);
    }

    const TransientMemoryStats& Stats() const { return allocator.GetStats(); }
};

} // namespace

TEST_CASE("Only resources with separate lifetimes share memory")
{
    Fixture test;
    test.Add(Texture(400), 0, 1);
    test.Add(Texture(400, nvrhi::Format::R32_FLOAT), 1, 2); // Overlaps the first one.
    test.Add(Texture(400, nvrhi::Format::R32_UINT), 2, 3);  // Only overlaps the second one.
    REQUIRE(test.Acquire());

    REQUIRE(test.backend.bindings.size() == 3);
    CHECK(test.backend.GetHeapCount() == 1);
    CHECK(test.backend.bindings[0].offset == 0);
    CHECK(test.backend.bindings[1].offset == 400);
    CHECK(test.backend.bindings[2].offset == 0);
    CHECK_FALSE(test.results[0].isReusingMemory);
    CHECK_FALSE(test.results[1].isReusingMemory);
    CHECK(test.results[2].isReusingMemory);
    CHECK(test.results[0].texture.Get() != test.results[2].texture.Get());
    CHECK(test.Stats().requestedBytes == 1200);
    CHECK(test.Stats().usedBytes == 800);
    CHECK(test.Stats().allocatedBytes == 1000);
    CHECK(test.Stats().resourceCount == 3);
    CHECK(test.Stats().heapCount == 1);
}

TEST_CASE("Offsets have the alignment of the resource, and textures and buffers different heaps")
{
    Fixture test;
    test.backend.alignment = 256;
    test.Add(Texture(300), 0, 0);
    test.Add(Texture(100), 0, 0);
    test.Add(Buffer(100), 0, 0);
    REQUIRE(test.Acquire());

    REQUIRE(test.backend.bindings.size() == 3);
    CHECK(test.backend.bindings[1].offset == 512);
    CHECK(test.backend.bindings[2].offset == 0);
    CHECK(test.backend.bindings[2].heap != test.backend.bindings[0].heap);
    CHECK(test.Stats().heapCount == 2);
}

TEST_CASE("Resources larger than a heap, or that cannot be bound, have their own memory")
{
    Fixture test;
    test.Add(Texture(1001), 0, 0);
    test.Add(Texture(1001), 1, 1);
    test.Add(Texture(1001), 1, 2);
    SUBCASE("Larger than a heap") {}
    SUBCASE("Rejected by the device")
    {
        test.backend.canPlace = false;
    }
    REQUIRE(test.Acquire());

    CHECK(test.backend.bindings.empty());
    CHECK(test.backend.GetHeapCount() == 0);
    CHECK(test.backend.committedCount == 2);
    CHECK(test.results[0].texture.Get() == test.results[1].texture.Get());
    CHECK(test.results[0].texture.Get() != test.results[2].texture.Get());
    CHECK_FALSE(test.results[0].isReusingMemory);
    CHECK(test.results[1].isReusingMemory);
    CHECK(test.Stats().requestedBytes == 3003);
    CHECK(test.Stats().usedBytes == 2002);
    CHECK(test.Stats().allocatedBytes == 2002);
}

TEST_CASE("Without aliasing only identical resources share, by being the same one")
{
    Fixture test;
    test.settings.isAliasingEnabled = false;
    test.Add(Texture(400), 0, 0);
    test.Add(Texture(400, nvrhi::Format::R32_FLOAT), 1, 1);
    test.Add(Texture(400), 2, 2);
    REQUIRE(test.Acquire());

    CHECK(test.backend.virtualCount == 0);
    CHECK(test.backend.committedCount == 2);
    CHECK(test.results[0].texture.Get() == test.results[2].texture.Get());
    CHECK(test.results[2].isReusingMemory);
    CHECK(test.Stats().requestedBytes == 1200);
    CHECK(test.Stats().usedBytes == 800);
    CHECK(test.Stats().heapCount == 0);
}

TEST_CASE("A repeated graph gets the same resources, without creating or allocating")
{
    Fixture test;
    SUBCASE("With aliasing") {}
    SUBCASE("Without aliasing")
    {
        test.settings.isAliasingEnabled = false;
    }
    test.Add(Texture(400), 0, 1);
    test.Add(Texture(400), 2, 3); // Identical: in the same place as the first one.
    test.Add(Texture(700), 1, 2);
    test.Add(Texture(2000), 0, 3);
    test.Add(Buffer(100), 0, 1);
    REQUIRE(test.Acquire());
    CHECK(test.results[0].texture.Get() == test.results[1].texture.Get());
    REQUIRE(test.Acquire());
    const std::vector<TransientResource> first = test.results;
    const int virtualCount = test.backend.virtualCount;
    const int committedCount = test.backend.committedCount;
    const std::size_t bindingCount = test.backend.bindings.size();

    const std::size_t before = AllocationCounter::GetCount();
    for (int frame = 0; frame < 4; ++frame)
    {
        test.results.assign(test.requests.size(), {});
        REQUIRE(test.allocator.Acquire(test.requests, test.results, test.settings));
    }
    CHECK(AllocationCounter::GetCount() == before);

    CHECK(test.backend.virtualCount == virtualCount);
    CHECK(test.backend.committedCount == committedCount);
    CHECK(test.backend.bindings.size() == bindingCount);
    for (std::size_t i = 0; i < first.size(); ++i)
    {
        CHECK(test.results[i].texture.Get() == first[i].texture.Get());
        CHECK(test.results[i].buffer.Get() == first[i].buffer.Get());
    }
}

TEST_CASE("What is not used is released after the retained graphs, and by ReleaseUnused")
{
    Fixture test;
    test.Add(Texture(400), 0, 0);
    test.Add(Texture(2000), 0, 0);
    REQUIRE(test.Acquire());
    CHECK(test.Stats().allocatedBytes == 3000);

    for (std::uint64_t i = 0; i < test.settings.retainedGraphs; ++i)
    {
        REQUIRE(test.allocator.Acquire({}, {}, test.settings));
        CHECK(test.Stats().allocatedBytes == 3000);
    }
    REQUIRE(test.allocator.Acquire({}, {}, test.settings));
    CHECK(test.Stats().allocatedBytes == 0);
    CHECK(test.Stats().heapCount == 0);

    REQUIRE(test.Acquire());
    test.allocator.ReleaseUnused();
    CHECK(test.Stats().allocatedBytes == 0);
    CHECK(test.Stats().heapCount == 0);
}

TEST_CASE("Heaps of an old size are not used again")
{
    Fixture test;
    test.Add(Texture(400), 0, 0);
    REQUIRE(test.Acquire());
    test.settings.heapBytes = 2000;
    REQUIRE(test.Acquire());

    CHECK(test.backend.GetHeapCount() == 2);
    CHECK(test.Stats().allocatedBytes == 3000);
    REQUIRE(test.backend.bindings.size() == 2);
    CHECK(test.backend.bindings[0].heap != test.backend.bindings[1].heap);
}

TEST_CASE("Without memory for a heap Acquire fails")
{
    Fixture test;
    test.backend.hasMemory = false;
    test.Add(Texture(400), 0, 0);
    CHECK_FALSE(test.Acquire());
}
