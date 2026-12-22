#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Transform/HierarchyComponent.h>
#include <RealityEngine/Transform/TransformComponent.h>
#include <RealityEngine/Transform/WorldTransformComponent.h>

#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <cstddef>
#include <random>
#include <vector>

using namespace reality::engine;
using reality::core::WorldTransform;

namespace
{

WorldTransform At(double x, double y = 0.0, double z = 0.0)
{
    WorldTransform transform;
    transform.m_position = {x, y, z};
    return transform;
}

Entity Spawn(World& world, const TransformDesc& desc = {})
{
    const Entity entity = world.Create();
    REQUIRE(world.GetTransforms().Add(entity, desc) == TransformResult::Success);
    return entity;
}

const WorldTransform& Cached(const World& world, Entity entity)
{
    return world.GetRegistry().get<WorldTransformComponent>(entity).Get();
}

bool IsDirty(const World& world, Entity entity)
{
    return world.GetRegistry().get<WorldTransformComponent>(entity).IsDirty();
}

std::vector<Entity> ChildrenOf(const World& world, Entity entity)
{
    std::vector<Entity> children;
    for (Entity child = world.GetRegistry().get<HierarchyComponent>(entity).GetFirstChild(); child != kNullEntity;
         child = world.GetRegistry().get<HierarchyComponent>(child).GetNextSibling())
    {
        children.push_back(child);
    }
    return children;
}

bool IsNear(const glm::dvec3& a, const glm::dvec3& b)
{
    return glm::length(a - b) < 1.0e-9;
}

} // namespace

TEST_CASE("Dirty flags mark descendants and Update composes them")
{
    World world;
    TransformHierarchy& transforms = world.GetTransforms();
    const Entity root = Spawn(world, {.m_local = At(1.0)});
    const Entity child = Spawn(world, {.m_local = At(2.0), .m_parent = root});
    const Entity grandchild = Spawn(world, {.m_local = At(4.0), .m_parent = child});
    const Entity other = Spawn(world);
    CHECK(transforms.HasPendingChanges());
    transforms.Update();
    CHECK_FALSE(transforms.HasPendingChanges());
    CHECK(Cached(world, grandchild).m_position.x == 7.0);

    REQUIRE(transforms.SetLocal(root, At(10.0)) == TransformResult::Success);
    CHECK(IsDirty(world, root));
    CHECK(IsDirty(world, child));
    CHECK(IsDirty(world, grandchild));
    CHECK_FALSE(IsDirty(world, other));
    CHECK(Cached(world, grandchild).m_position.x == 7.0); // Stale until Update.
    CHECK(transforms.GetWorld(grandchild).m_position.x == 16.0);
    transforms.Update();
    CHECK(Cached(world, grandchild).m_position.x == 16.0);
    CHECK_FALSE(IsDirty(world, grandchild));
}

TEST_CASE("SetParent rejects cycles without changing anything")
{
    World world;
    TransformHierarchy& transforms = world.GetTransforms();
    const Entity root = Spawn(world, {.m_local = At(1.0)});
    const Entity child = Spawn(world, {.m_parent = root});
    const Entity grandchild = Spawn(world, {.m_parent = child});
    transforms.Update();

    for (const Entity parent : {root, child, grandchild})
    {
        CHECK(transforms.SetParent(root, parent) == TransformResult::Cycle);
    }
    CHECK(transforms.SetParent(grandchild, grandchild) == TransformResult::Cycle);
    CHECK(world.GetRegistry().get<HierarchyComponent>(root).GetParent() == kNullEntity);
    CHECK(ChildrenOf(world, root) == std::vector<Entity>{child});
    CHECK(ChildrenOf(world, child) == std::vector<Entity>{grandchild});
    CHECK(ChildrenOf(world, grandchild).empty());
    CHECK_FALSE(transforms.HasPendingChanges());
    CHECK(transforms.SetParent(root, world.Create()) == TransformResult::NoTransform);
    CHECK(transforms.SetParent(world.Create(), root) == TransformResult::NoTransform);
}

TEST_CASE("Children keep the order in which they were attached")
{
    World world;
    TransformHierarchy& transforms = world.GetTransforms();
    const Entity parent = Spawn(world);
    const Entity a = Spawn(world, {.m_parent = parent});
    const Entity b = Spawn(world, {.m_parent = parent});
    const Entity c = Spawn(world, {.m_parent = parent});
    CHECK(ChildrenOf(world, parent) == std::vector<Entity>{a, b, c});

    CHECK(transforms.SetParent(a, parent) == TransformResult::Success); // Same: not even the order.
    CHECK(ChildrenOf(world, parent) == std::vector<Entity>{a, b, c});

    REQUIRE(transforms.SetParent(b, kNullEntity) == TransformResult::Success);
    CHECK(ChildrenOf(world, parent) == std::vector<Entity>{a, c});
    REQUIRE(transforms.SetParent(a, kNullEntity) == TransformResult::Success);
    REQUIRE(transforms.SetParent(c, kNullEntity) == TransformResult::Success);
    CHECK(ChildrenOf(world, parent).empty());
    REQUIRE(transforms.SetParent(b, parent) == TransformResult::Success);
    REQUIRE(transforms.SetParent(a, parent) == TransformResult::Success);
    CHECK(ChildrenOf(world, parent) == std::vector<Entity>{b, a});
}

TEST_CASE("SetParent with KeepWorld and KeepLocal")
{
    World world;
    TransformHierarchy& transforms = world.GetTransforms();
    WorldTransform parentLocal = At(5.0, 1.0, -2.0);
    parentLocal.m_rotation = glm::angleAxis(0.7, glm::dvec3(0.0, 1.0, 0.0));
    parentLocal.m_scale = glm::dvec3(2.0);
    const Entity parent = Spawn(world, {.m_local = parentLocal});
    const Entity keepWorld = Spawn(world, {.m_local = At(1.0, 2.0, 3.0)});
    const Entity keepLocal = Spawn(world, {.m_local = At(1.0, 2.0, 3.0)});

    REQUIRE(transforms.SetParent(keepWorld, parent) == TransformResult::Success);
    REQUIRE(transforms.SetParent(keepLocal, parent, ReparentMode::KeepLocal) == TransformResult::Success);
    CHECK(IsNear(transforms.GetWorld(keepWorld).m_position, {1.0, 2.0, 3.0}));
    CHECK(IsNear(transforms.GetWorld(keepWorld).m_scale, glm::dvec3(1.0)));
    CHECK(world.GetRegistry().get<TransformComponent>(keepLocal).GetLocal().m_position == glm::dvec3(1.0, 2.0, 3.0));
    CHECK(IsNear(transforms.GetWorld(keepLocal).m_position, parentLocal.TransformPoint({1.0, 2.0, 3.0})));

    REQUIRE(transforms.SetWorld(keepLocal, At(-3.0)) == TransformResult::Success);
    transforms.Update();
    CHECK(IsNear(Cached(world, keepLocal).m_position, {-3.0, 0.0, 0.0}));

    REQUIRE(transforms.SetParent(keepLocal, kNullEntity) == TransformResult::Success);
    CHECK(IsNear(world.GetRegistry().get<TransformComponent>(keepLocal).GetLocal().m_position, {-3.0, 0.0, 0.0}));
}

TEST_CASE("A parent with a zero scale has no local transform for a world one")
{
    World world;
    TransformHierarchy& transforms = world.GetTransforms();
    WorldTransform flat;
    flat.m_scale = {1.0, 0.0, 1.0};
    const Entity parent = Spawn(world, {.m_local = flat});
    const Entity entity = Spawn(world, {.m_local = At(3.0)});
    transforms.Update();

    CHECK(transforms.SetParent(entity, parent) == TransformResult::SingularParent);
    CHECK(world.GetRegistry().get<HierarchyComponent>(entity).GetParent() == kNullEntity);
    CHECK_FALSE(transforms.HasPendingChanges());
    REQUIRE(transforms.SetParent(entity, parent, ReparentMode::KeepLocal) == TransformResult::Success);
    CHECK(transforms.SetWorld(entity, At(1.0)) == TransformResult::SingularParent);
    CHECK(world.GetRegistry().get<TransformComponent>(entity).GetLocal().m_position.x == 3.0);
}

TEST_CASE("Reparenting from a dirty parent to a clean one updates the entity")
{
    World world;
    TransformHierarchy& transforms = world.GetTransforms();
    const Entity dirty = Spawn(world, {.m_local = At(1.0)});
    const Entity clean = Spawn(world, {.m_local = At(100.0)});
    const Entity entity = Spawn(world, {.m_local = At(2.0), .m_parent = dirty});
    const Entity child = Spawn(world, {.m_local = At(3.0), .m_parent = entity});
    transforms.Update();

    REQUIRE(transforms.SetLocal(dirty, At(10.0)) == TransformResult::Success);
    REQUIRE(transforms.SetParent(entity, clean, ReparentMode::KeepLocal) == TransformResult::Success);
    transforms.Update();
    CHECK(Cached(world, entity).m_position.x == 102.0);
    CHECK(Cached(world, child).m_position.x == 105.0);
    CHECK_FALSE(IsDirty(world, entity));
    CHECK_FALSE(IsDirty(world, child));
}

TEST_CASE("Destroying a subtree keeps the rest consistent")
{
    World world;
    TransformHierarchy& transforms = world.GetTransforms();
    const Entity root = Spawn(world);
    const Entity first = Spawn(world, {.m_parent = root});
    const Entity middle = Spawn(world, {.m_parent = root});
    const Entity last = Spawn(world, {.m_parent = root});
    const Entity deep = Spawn(world, {.m_parent = middle});
    const Entity deeper = Spawn(world, {.m_parent = deep});

    world.Destroy(middle); // With changes pending.
    CHECK_FALSE(world.IsAlive(middle));
    CHECK_FALSE(world.IsAlive(deep));
    CHECK_FALSE(world.IsAlive(deeper));
    CHECK(ChildrenOf(world, root) == std::vector<Entity>{first, last});

    const Entity reused = world.Create(); // May take the index of one in the list of changes.
    transforms.Update();
    CHECK_FALSE(world.GetRegistry().all_of<TransformComponent>(reused));
    CHECK_FALSE(IsDirty(world, last));
    world.Destroy(root);
    CHECK_FALSE(world.IsAlive(first));
    CHECK_FALSE(world.IsAlive(last));
}

TEST_CASE("Random changes give the same transforms before and after Update")
{
    World world;
    TransformHierarchy& transforms = world.GetTransforms();
    std::vector<Entity> entities;
    for (int i = 0; i < 40; ++i)
    {
        entities.push_back(Spawn(world));
    }
    std::mt19937 random(1234);
    const auto next = [&](std::size_t count) { return static_cast<std::size_t>(random()) % count; };
    for (int step = 0; step < 3000; ++step)
    {
        const Entity entity = entities[next(entities.size())];
        WorldTransform local = At(static_cast<double>(next(7)), static_cast<double>(next(5)));
        local.m_rotation = glm::angleAxis(0.1 * static_cast<double>(next(60)), glm::dvec3(0.0, 0.0, 1.0));
        local.m_scale = glm::dvec3(1.0, next(2) == 0 ? 1.0 : 1.25, 1.0);
        if (next(2) == 0)
        {
            static_cast<void>(transforms.SetLocal(entity, local));
        }
        else
        {
            static_cast<void>(transforms.SetParent(entity, entities[next(entities.size())], ReparentMode::KeepLocal));
        }
        if (next(10) != 0)
        {
            continue;
        }
        std::vector<WorldTransform> before;
        for (const Entity each : entities)
        {
            before.push_back(transforms.GetWorld(each));
        }
        transforms.Update();
        for (std::size_t i = 0; i < entities.size(); ++i)
        {
            const WorldTransform& after = Cached(world, entities[i]);
            REQUIRE_FALSE(IsDirty(world, entities[i]));
            REQUIRE(before[i].m_position == after.m_position);
            REQUIRE(before[i].m_scale == after.m_scale);
            REQUIRE(before[i].m_rotation == after.m_rotation);
            // And it is what composing from the root gives.
            const Entity parent = world.GetRegistry().get<HierarchyComponent>(entities[i]).GetParent();
            const WorldTransform& localNow = world.GetRegistry().get<TransformComponent>(entities[i]).GetLocal();
            const WorldTransform expected =
                parent == kNullEntity ? localNow : WorldTransform::Compose(Cached(world, parent), localNow);
            REQUIRE(after.m_position == expected.m_position);
        }
    }
}

TEST_CASE("A chain of 100k entities does not overflow the stack")
{
    constexpr int kCount = 100'000;
    World world;
    TransformHierarchy& transforms = world.GetTransforms();
    const Entity root = Spawn(world, {.m_local = At(1.0)});
    Entity last = root;
    for (int i = 1; i < kCount; ++i)
    {
        last = Spawn(world, {.m_local = At(1.0), .m_parent = last});
    }
    CHECK(transforms.GetWorld(last).m_position.x == kCount);
    CHECK(transforms.SetParent(root, last) == TransformResult::Cycle);
    transforms.Update();
    CHECK(Cached(world, last).m_position.x == kCount);

    REQUIRE(transforms.SetLocal(root, At(2.0)) == TransformResult::Success);
    CHECK(IsDirty(world, last));
    transforms.Update();
    CHECK(Cached(world, last).m_position.x == kCount + 1);

    world.Destroy(root);
    CHECK_FALSE(world.IsAlive(last));
}

TEST_CASE("TransformHierarchy asserts on misuse")
{
    World world;
    TransformHierarchy& transforms = world.GetTransforms();
    const Entity entity = Spawn(world);
    ScopedAssertRecorder recorder;
    CHECK(transforms.Add(entity) != TransformResult::Success);
    CHECK(transforms.Add(kNullEntity) != TransformResult::Success);
#if !REALITY_SHIPPING
    CHECK(recorder.GetCount() == 2);
#endif
}
