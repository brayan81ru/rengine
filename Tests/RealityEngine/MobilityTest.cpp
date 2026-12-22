#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include <doctest/doctest.h>

using namespace reality::engine;
using reality::core::WorldTransform;

namespace
{

Entity Spawn(World& world, Mobility mobility, Entity parent = kNullEntity)
{
    const Entity entity = world.Create();
    REQUIRE(world.GetTransforms().Add(entity, {.m_parent = parent, .m_mobility = mobility})
            == TransformResult::Success);
    return entity;
}

} // namespace

TEST_CASE("A child is at least as mobile as its parent")
{
    World world;
    TransformHierarchy& transforms = world.GetTransforms();
    const Entity movable = Spawn(world, Mobility::Movable);
    const Entity stationary = Spawn(world, Mobility::Stationary);
    const Entity child = Spawn(world, Mobility::Stationary, stationary);

    const Entity rejected = world.Create();
    CHECK(transforms.Add(rejected, {.m_parent = movable, .m_mobility = Mobility::Static})
          == TransformResult::MobilityConflict);
    CHECK_FALSE(world.GetRegistry().all_of<TransformComponent>(rejected));
    CHECK(transforms.SetParent(stationary, movable) == TransformResult::MobilityConflict);
    CHECK(transforms.SetMobility(child, Mobility::Static) == TransformResult::MobilityConflict); // Its parent.
    CHECK(transforms.SetMobility(stationary, Mobility::Movable) == TransformResult::MobilityConflict); // Its child.
    CHECK(transforms.SetMobility(child, Mobility::Movable) == TransformResult::Success);
    CHECK(transforms.SetMobility(stationary, Mobility::Static) == TransformResult::Success);
    CHECK(world.GetRegistry().get<TransformComponent>(stationary).GetMobility() == Mobility::Static);
    CHECK(transforms.SetMobility(world.Create(), Mobility::Static) == TransformResult::NoTransform);
}

TEST_CASE("While mobility is locked only what is Movable changes")
{
    World world;
    TransformHierarchy& transforms = world.GetTransforms();
    const Entity movable = Spawn(world, Mobility::Movable);
    const Entity fixed = Spawn(world, Mobility::Static);
    const Entity stationary = Spawn(world, Mobility::Stationary);
    transforms.Update();
    transforms.SetMobilityLocked(true);

    for (const Entity entity : {fixed, stationary})
    {
        CHECK(transforms.SetLocal(entity, WorldTransform{}) == TransformResult::NotMovable);
        CHECK(transforms.SetWorld(entity, WorldTransform{}) == TransformResult::NotMovable);
        CHECK(transforms.SetParent(entity, movable) == TransformResult::NotMovable);
    }
    CHECK_FALSE(transforms.HasPendingChanges());
    CHECK(transforms.SetMobility(movable, Mobility::Static) == TransformResult::NotMovable);
    CHECK(transforms.SetMobility(fixed, Mobility::Movable) == TransformResult::NotMovable);
    CHECK(transforms.SetMobility(fixed, Mobility::Static) == TransformResult::Success); // No change.
    CHECK(transforms.SetLocal(movable, WorldTransform{}) == TransformResult::Success);
    CHECK(transforms.SetParent(movable, fixed) == TransformResult::Success);
    static_cast<void>(Spawn(world, Mobility::Static, fixed)); // New objects may appear.

    transforms.SetMobilityLocked(false);
    CHECK(transforms.SetLocal(fixed, WorldTransform{}) == TransformResult::Success);
}
