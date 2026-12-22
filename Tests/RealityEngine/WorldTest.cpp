#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

using namespace reality::engine;

namespace
{

std::uint64_t IndexOf(Entity entity)
{
    return static_cast<std::uint64_t>(entity) & 0xFFFF'FFFFull;
}

} // namespace

TEST_CASE("World creates and destroys 100k entities and reuses their indices with other ids")
{
    constexpr std::size_t kCount = 100'000;
    World world;
    std::vector<Entity> first;
    first.reserve(kCount);
    for (std::size_t i = 0; i < kCount; ++i)
    {
        first.push_back(world.Create());
        if (i % 2 == 0)
        {
            REQUIRE(world.GetTransforms().Add(first.back()) == TransformResult::Success);
        }
    }
    for (const Entity entity : first)
    {
        world.Destroy(entity);
    }
    CHECK(std::ranges::none_of(first, [&](Entity entity) { return world.IsAlive(entity); }));
    CHECK(world.GetRegistry().view<TransformComponent>().size() == 0);

    std::vector<std::uint64_t> oldIndices;
    std::vector<std::uint64_t> newIndices;
    std::vector<Entity> second;
    for (std::size_t i = 0; i < kCount; ++i)
    {
        second.push_back(world.Create());
        oldIndices.push_back(IndexOf(first[i]));
        newIndices.push_back(IndexOf(second.back()));
    }
    std::ranges::sort(oldIndices);
    std::ranges::sort(newIndices);
    CHECK(oldIndices == newIndices);
    CHECK(std::ranges::none_of(first, [&](Entity entity) { return world.IsAlive(entity); }));
    CHECK(std::ranges::all_of(second, [&](Entity entity) { return world.IsAlive(entity); }));
    CHECK_FALSE(world.IsAlive(kNullEntity));
}

TEST_CASE("World::DestroyLater waits for the flush and accepts duplicates and dead entities")
{
    World world;
    const Entity parent = world.Create();
    const Entity child = world.Create();
    REQUIRE(world.GetTransforms().Add(parent) == TransformResult::Success);
    REQUIRE(world.GetTransforms().Add(child, {.m_parent = parent}) == TransformResult::Success);
    const Entity other = world.Create();

    world.DestroyLater(parent);
    world.DestroyLater(child); // Dies with its parent, earlier in the list.
    world.DestroyLater(parent);
    world.DestroyLater(kNullEntity);
    CHECK(world.IsAlive(parent));
    CHECK(world.IsAlive(child));

    ScopedAssertRecorder recorder;
    world.FlushDestroyed();
    CHECK_FALSE(world.IsAlive(parent));
    CHECK_FALSE(world.IsAlive(child));
    CHECK(world.IsAlive(other));

    world.DestroyLater(parent);
    world.FlushDestroyed();
    CHECK(recorder.GetCount() == 0);
}
