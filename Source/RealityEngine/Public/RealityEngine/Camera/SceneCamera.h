#pragma once

#include <RealityEngine/Scene/Entity.h>

namespace reality::engine
{

class SceneEntityIds;
class World;

// The camera with which a scene is seen when nobody chooses another one. The game renders with it, and the editor takes its
// pose at the start and its optics (exposure, lens) always, so both must ask here.
//
// Stateless. Threads: see World.
class SceneCamera
{
public:
    SceneCamera() = delete;

    // Of the entities with a CameraComponent and a WorldTransformComponent, the one with the smallest SceneEntityId: the
    // same in every run and in every program, unlike the order of a view. One without id comes after all the others.
    // kNullEntity: there is none.
    static Entity Find(const World& world, const SceneEntityIds& ids);
};

} // namespace reality::engine
