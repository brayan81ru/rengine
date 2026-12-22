#pragma once

#include <RealityEngine/Scene/Entity.h>
#include <RealityEngine/Serialization/SceneEntityId.h>

namespace reality::engine
{

// An entity that comes from a prefab: SceneSaver writes only how it differs from it. An entity without this one that
// hangs from the instance was added to it, and is saved as any other.
//
// Written by SceneLoader and PrefabLinks. Not reflected. Threads: see World.
struct PrefabMemberComponent
{
    Entity m_instance = kNullEntity; // The root, with the PrefabInstanceComponent.
    SceneEntityId m_local; // Its id in the prefab, with the prefabs inside of it already expanded.
};

} // namespace reality::engine
