#include <RealityEngine/Camera/SceneCamera.h>

#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Transform/WorldTransformComponent.h>

#include <cstdint>
#include <limits>

namespace reality::engine
{

Entity SceneCamera::Find(const World& world, const SceneEntityIds& ids)
{
    Entity found = kNullEntity;
    std::uint64_t foundId = std::numeric_limits<std::uint64_t>::max();
    const auto view = world.GetRegistry().view<const CameraComponent, const WorldTransformComponent>();
    for (const Entity entity : view)
    {
        const std::uint64_t id = ids.Get(entity).m_value;
        // Zero is "no id", which comes after all the others.
        const std::uint64_t order = id != 0 ? id : std::numeric_limits<std::uint64_t>::max();
        if (found == kNullEntity || order < foundId)
        {
            found = entity;
            foundId = order;
        }
    }
    return found;
}

} // namespace reality::engine
