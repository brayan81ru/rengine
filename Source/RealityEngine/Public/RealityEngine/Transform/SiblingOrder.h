#pragma once

#include <RealityEngine/Scene/Entity.h>
#include <RealityEngine/Transform/ReparentMode.h>
#include <RealityEngine/Transform/TransformResult.h>

#include <vector>

namespace reality::engine
{

class SceneEntityIds;
class World;

// The order of the entities under a parent, and of those without one, with the same operations for both. For tools.
//
// The entities without transform have no parent, so they are among the roots. Stateless. Threads: see World.
class SiblingOrder
{
public:
    SiblingOrder() = delete;

    // Those without parent, in their order: the one in which SceneSaver writes them. It sorts them: keep the result.
    static std::vector<Entity> GetRoots(const World& world, const SceneEntityIds& ids);

    // kNullEntity if it is the last one. Constant time with a parent; without it, as GetRoots.
    static Entity GetNext(const World& world, const SceneEntityIds& ids, Entity entity);

    // Puts entity under parent (kNullEntity: none), just before next (kNullEntity: the last one). It also reorders under the
    // same parent, and then the local transform does not change by a single bit.
    //
    // An error of TransformHierarchy::SetParent changes nothing. next: a child of parent, or without one if parent is none,
    // and not the entity (asserted).
    static TransformResult Move(World& world, const SceneEntityIds& ids, Entity entity, Entity parent, Entity next,
                                ReparentMode mode = ReparentMode::KeepWorld);

private:
    friend class SceneFragments; // It places many roots at once.

    // roots: all of them, in their new order.
    static void SetRootOrder(World& world, const std::vector<Entity>& roots);
};

} // namespace reality::engine
