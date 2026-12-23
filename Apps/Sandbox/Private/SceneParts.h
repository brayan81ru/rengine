#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityCore/Math/WorldTransform.h>
#include <RealityEngine/Scene/Entity.h>
#include <RealityEngine/Transform/Mobility.h>

#include <string_view>

namespace reality::engine
{
class World;
}

namespace reality::sandbox
{

// The pieces that SceneBuilder and NightSceneBuilder put in the world.
class SceneParts
{
public:
    // A box, or a panel of one side.
    struct Block
    {
        glm::dvec3 position{0.0}; // Of its center.
        glm::dvec3 size{1.0};
        double yaw = 0.0; // Degrees.
        double pitch = 0.0;
    };

    SceneParts() = delete;

    static core::WorldTransform GetTransform(const Block& block);

    static engine::Entity AddEntity(engine::World& world, const core::WorldTransform& transform,
                                    engine::Mobility mobility = engine::Mobility::Movable);

    // Static: the shadow maps keep what does not move. material: in place of the one of the mesh. Empty: that one.
    static engine::Entity AddMesh(engine::World& world, std::string_view path, const core::WorldTransform& transform,
                                  std::string_view material = {}, engine::Mobility mobility = engine::Mobility::Static);
    static engine::Entity AddBlock(engine::World& world, const Block& block);

    // Looking from position to target.
    static core::WorldTransform GetLampTransform(const glm::dvec3& position, const glm::dvec3& target);
};

} // namespace reality::sandbox
