#pragma once

#include <RealityEngine/Scene/Entity.h>

namespace reality::engine
{
class World;
}

namespace reality::sandbox
{

// A flashlight in the right hand of whoever looks: a spot light, child of the camera. CVar, read by every Update:
// sys.Sandbox.Flashlight. Defaults to false.
//
// Threads: the Game Thread.
class SandboxFlashlight
{
public:
    // Changes sys.Sandbox.Flashlight.
    static void Toggle();

    // Once per frame, before the world transforms are updated: creates or destroys the light.
    void Update(engine::World& world, engine::Entity camera);

    // After a scene is loaded: destroys the one that came with it, because Update makes it again.
    void Reset(engine::World& world);

private:
    engine::Entity m_entity = engine::kNullEntity;
};

} // namespace reality::sandbox
