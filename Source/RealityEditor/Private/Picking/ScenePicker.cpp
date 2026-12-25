#include <RealityEditor/Picking/ScenePicker.h>

#include <RealityCore/Assets/MeshView.h>
#include <RealityEditor/Picking/MeshRaycaster.h>
#include <RealityEditor/Picking/PickMeshes.h>
#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/RenderBridge/RenderMeshInfo.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include <algorithm>
#include <limits>
#include <vector>

namespace reality::editor
{

std::optional<PickHit> ScenePicker::Poll()
{
    if (!m_ray)
    {
        return std::nullopt;
    }
    struct Candidate
    {
        double distance;
        engine::Entity entity;
        core::AssetId mesh;
        core::WorldTransform transform;
    };

    const engine::SceneContext context = m_scene.GetContext();
    std::vector<Candidate> candidates;
    const auto view = context.world.GetRegistry().view<const engine::MeshComponent, const engine::TransformComponent>();
    for (const engine::Entity entity : view)
    {
        const engine::MeshComponent& mesh = view.get<const engine::MeshComponent>(entity);
        const engine::RenderMeshInfo* const info = mesh.m_isVisible ? m_scene.FindMesh(mesh.m_mesh) : nullptr;
        if (info == nullptr)
        {
            continue;
        }
        const core::WorldTransform transform = context.world.GetTransforms().GetWorld(entity);
        if (const std::optional<double> distance = MeshRaycaster::HitBounds(*m_ray, info->bounds, transform))
        {
            candidates.push_back({*distance, entity, mesh.m_mesh, transform});
        }
    }
    std::ranges::sort(candidates, {}, &Candidate::distance);

    double nearest = std::numeric_limits<double>::max();
    engine::Entity hit = engine::kNullEntity;
    std::uint32_t slot = 0;
    for (const Candidate& candidate : candidates)
    {
        if (candidate.distance >= nearest)
        {
            break; // The boxes that are left start behind what was hit.
        }
        std::optional<MeshHit> found = MeshHit{.m_distance = candidate.distance};
        if (m_meshes != nullptr)
        {
            const core::AssetHandle<core::MeshView> handle = m_meshes->Request(candidate.mesh);
            if (handle.GetStatus() == core::AssetLoadStatus::Pending)
            {
                return std::nullopt;
            }
            if (const core::MeshView* const mesh = handle.Get())
            {
                found = MeshRaycaster::HitTriangles(*m_ray, *mesh, candidate.transform);
            }
        }
        if (found && found->m_distance < nearest)
        {
            nearest = found->m_distance;
            slot = found->m_materialSlot;
            hit = candidate.entity;
        }
    }
    m_ray.reset();
    return hit == engine::kNullEntity ? PickHit{} : PickHit{context.ids.GetOrCreate(hit), nearest, slot};
}

} // namespace reality::editor
