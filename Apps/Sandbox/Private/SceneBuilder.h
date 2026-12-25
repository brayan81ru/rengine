#pragma once

#include "SceneEntities.h"

#include <RealityCore/Math/WorldTransform.h>

namespace reality::engine
{
class World;
}

namespace reality::sandbox
{

// The content of the 3D scene, all of it Static but what SandboxMotion moves: a ground of 400 m, a grid of spheres with
// one roughness per column (0.05 to 1, left to right) and one metallic per row (0 to 1, bottom to top), some props,
// four balls with materials made of text files, a still lamp of each preset of LightPresets, the camera, the Sun and
// the sky. Around them, what is needed to judge
// the shadows, listed in docs/architecture/shadows.md, and behind the camera
// what NightSceneBuilder adds. The meshes are those cooked from Projects/Sandbox/Assets.
//
// CVars of the initial pose of the camera: sys.Sandbox.Camera.Height, .Distance, .Side (meters), .Yaw and .Pitch
// (degrees).
class SceneBuilder
{
public:
    SceneBuilder() = delete;

    // world: empty.
    static SceneEntities Build(engine::World& world);

    static core::WorldTransform GetCameraPose();
};

} // namespace reality::sandbox
