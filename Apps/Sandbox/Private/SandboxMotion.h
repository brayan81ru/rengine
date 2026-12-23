#pragma once

#include "SceneEntities.h"

namespace reality::engine
{
class World;
}

namespace reality::sandbox
{

// What moves in the scene, to see that its shadow follows it and nothing else changes: a bar that turns, a ball that
// crosses in front of the camera and comes back, and a bulb that swings.
//
// CVar, read by every Update: sys.Sandbox.Motion.Speed, 0 stops them. Defaults to 1.
//
// Threads: the Game Thread.
class SandboxMotion
{
public:
    // Once per frame. Nothing for the entities that are not there.
    void Update(engine::World& world, const SceneEntities& entities, float seconds);

private:
    double m_time = 0.0; // Seconds of movement.
};

} // namespace reality::sandbox
