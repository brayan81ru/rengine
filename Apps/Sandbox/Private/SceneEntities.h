#pragma once

#include "SceneProp.h"

#include <RealityEngine/Scene/Entity.h>

#include <vector>

namespace reality::sandbox
{

// The entities of the 3D scene that change after it is built. See SceneBuilder.
struct SceneEntities
{
    engine::Entity camera = engine::kNullEntity;
    engine::Entity sun = engine::kNullEntity;
    engine::Entity sky = engine::kNullEntity;
    // Those that SandboxMotion moves: the only meshes of the scene that are not in a prefab and are Movable.
    engine::Entity spinner = engine::kNullEntity;
    engine::Entity walker = engine::kNullEntity;
    engine::Entity bulb = engine::kNullEntity; // The light that it moves too. See NightSceneBuilder.
    std::vector<SceneProp> props; // The meshes that stand on the floor.
};

} // namespace reality::sandbox
