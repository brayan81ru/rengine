#pragma once

#include <RealityEngine/Scene/Entity.h>

namespace reality::sandbox
{

// The entities of the 3D scene that change after it is built. See SceneBuilder.
struct SceneEntities
{
    engine::Entity camera = engine::kNullEntity;
    engine::Entity sun = engine::kNullEntity;
    engine::Entity sky = engine::kNullEntity;
};

} // namespace reality::sandbox
