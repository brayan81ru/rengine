#include <RealityEditor/Scene/SceneBounds.h>

#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEditor/Viewport/EditorCamera.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/RenderBridge/RenderMeshInfo.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include <algorithm>

namespace reality::editor
{
namespace
{

constexpr double kEmptyDistance = 6.0; // Meters, of the previous editor.
constexpr double kExtentsFactor = 2.5;

} // namespace

core::WorldAabb SceneBounds::Get(IEditedScene& scene, engine::Entity entity)
{
    const engine::SceneContext context = scene.GetContext();
    const engine::Registry& registry = context.world.GetRegistry();
    const engine::MeshComponent* const mesh = registry.try_get<engine::MeshComponent>(entity);
    if (mesh == nullptr || !registry.all_of<engine::TransformComponent>(entity))
    {
        return {};
    }
    const engine::RenderMeshInfo* const info = scene.FindMesh(mesh->m_mesh);
    return info != nullptr ? context.world.GetTransforms().GetWorld(entity).TransformBounds(info->bounds)
                           : core::WorldAabb();
}

bool SceneBounds::Focus(IEditedScene& scene, std::span<const engine::SceneEntityId> entities, EditorCamera& camera)
{
    const engine::SceneContext context = scene.GetContext();
    core::WorldAabb boxes;
    core::WorldAabb positions;
    for (const engine::SceneEntityId id : entities)
    {
        const engine::Entity entity = context.ids.Find(id);
        if (entity == engine::kNullEntity || !context.world.GetRegistry().all_of<engine::TransformComponent>(entity))
        {
            continue;
        }
        positions.Expand(context.world.GetTransforms().GetWorld(entity).m_position);
        if (const core::WorldAabb box = Get(scene, entity); !box.IsEmpty())
        {
            boxes.Expand(box);
        }
    }
    if (positions.IsEmpty())
    {
        return false;
    }
    if (boxes.IsEmpty())
    {
        camera.Focus(positions.GetCenter(), kEmptyDistance);
        return true;
    }
    boxes.Expand(positions);
    camera.Focus(boxes.GetCenter(), std::max(glm::length(boxes.GetExtents()) * kExtentsFactor, 1.0) + 1.0);
    return true;
}

} // namespace reality::editor
