#pragma once

#include <RealityEngine/Scene/Entity.h>

namespace reality::engine
{

class World;

// The relation between the entities of a scene and the prefabs that they come from. Stateless. Threads: see World.
class PrefabLinks
{
public:
    PrefabLinks() = delete;

    // The root of the instance that the entity belongs to, or kNullEntity. entity: alive (asserted).
    static Entity GetInstance(const World& world, Entity entity);

    // Makes the entities of an instance ordinary ones, which keep everything, also their SceneEntityId, but no longer
    // follow the prefab. The way out of SceneResult::UnsupportedPrefabChange. instance: a root (asserted).
    static void Unpack(World& world, Entity instance);
};

} // namespace reality::engine
