#pragma once

#include <RealityEngine/Scene/Entity.h>

#include <vector>

namespace reality::engine
{
class World;
}

namespace reality::sandbox
{

// Colored point and spot lights that move in circles over the floor, one of every four a spot from above. They are
// entities with their components and a tag. The still lamps of the presets are of SceneBuilder.
//
// CVars, read by every call:
// - sys.Sandbox.Lights.Count: from 0 to 1024. Defaults to 256.
// - sys.Sandbox.Lights.Intensity: candela of a point light; a spot has eight times more. Defaults to 16.
// - sys.Sandbox.Lights.Range: meters of a point light; a spot reaches three times farther. Defaults to 2.
// - sys.Sandbox.Lights.Shadows: whether they cast them. Defaults to false.
// - sys.Sandbox.Lights.Speed: of the movement, 0 stops it. Defaults to 1.
//
// Threads: the Game Thread.
class SandboxLights
{
public:
    // Once per frame, before the world transforms are updated: creates or destroys lights and moves them.
    void Update(engine::World& world, float seconds);

    // After a scene is loaded: destroys those that came with it, because Update makes them again.
    void Reset(engine::World& world);

private:
    std::vector<engine::Entity> m_entities;
    double m_time = 0.0; // Seconds of movement.
};

} // namespace reality::sandbox
