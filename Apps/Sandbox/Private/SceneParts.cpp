#include "SceneParts.h"

#include <RealityCore/Formats/AssetId.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/Scene/World.h>

#include <glm/gtc/quaternion.hpp>

#include <cmath>

namespace reality::sandbox
{

core::WorldTransform SceneParts::GetTransform(const Block& block)
{
    core::WorldTransform transform;
    transform.m_position = block.position;
    transform.m_rotation = glm::angleAxis(glm::radians(block.yaw), glm::dvec3(0.0, 1.0, 0.0))
        * glm::angleAxis(glm::radians(block.pitch), glm::dvec3(1.0, 0.0, 0.0));
    transform.m_scale = block.size;
    return transform;
}

engine::Entity SceneParts::AddEntity(engine::World& world, const core::WorldTransform& transform,
                                     engine::Mobility mobility)
{
    const engine::Entity entity = world.Create();
    // Cannot fail: a new entity without a parent.
    static_cast<void>(world.GetTransforms().Add(entity, {.m_local = transform, .m_mobility = mobility}));
    return entity;
}

engine::Entity SceneParts::AddMesh(engine::World& world, std::string_view path, const core::WorldTransform& transform,
                                   std::string_view material, engine::Mobility mobility)
{
    const engine::Entity entity = AddEntity(world, transform, mobility);
    engine::MeshComponent& mesh = world.GetRegistry().emplace<engine::MeshComponent>(entity);
    mesh.m_mesh = core::AssetId::FromPath(path);
    if (!material.empty())
    {
        mesh.m_materials = {core::AssetId::FromPath(material)};
    }
    return entity;
}

engine::Entity SceneParts::AddBlock(engine::World& world, const Block& block)
{
    return AddMesh(world, "Props/Block.rmesh", GetTransform(block));
}

core::WorldTransform SceneParts::GetLampTransform(const glm::dvec3& position, const glm::dvec3& target)
{
    core::WorldTransform transform;
    transform.m_position = position;
    const glm::dvec3 forward = glm::normalize(target - position);
    // Straight down, the up of the world gives no orientation.
    const glm::dvec3 up = std::abs(forward.y) > 0.99 ? glm::dvec3(0.0, 0.0, -1.0) : glm::dvec3(0.0, 1.0, 0.0);
    transform.m_rotation = glm::quatLookAt(forward, up);
    return transform;
}

} // namespace reality::sandbox
