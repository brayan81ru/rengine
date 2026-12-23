#include "ForwardPlus/TranslucentDrawList.h"

#include "Culling/CullingView.h"
#include "Culling/InstanceBounds.h"
#include "GpuScene/GpuScene.h"
#include "GpuScene/MeshTables.h"
#include "GpuScene/ProxyMaterials.h"
#include "Resources/SceneResources.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Math/Frustum.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <algorithm>
#include <cstddef>
#include <functional>

namespace reality::renderer
{
namespace
{

// From the camera to the center of the box of a submesh.
float GetDistance(const GpuInstanceData& instance, const glm::vec4& translation, const core::MeshSubmesh& submesh) noexcept
{
    glm::vec3 local;
    for (int axis = 0; axis < 3; ++axis)
    {
        local[axis] = (submesh.m_boundsMin[axis] + submesh.m_boundsMax[axis]) * 0.5f;
    }
    glm::vec3 center;
    for (int row = 0; row < 3; ++row)
    {
        center[row] = glm::dot(glm::vec3(instance.localToWorld[row]), local) + translation[row];
    }
    return glm::length(center);
}

} // namespace

void TranslucentDrawList::Build(const SceneProxy& scene, const GpuScene& gpuScene, const MeshTables& meshes,
                                const SceneResources& resources, const CullingView& view)
{
    m_draws.clear();
    const std::span<const std::uint32_t> slots = gpuScene.GetProxySlots();
    const std::span<const GpuInstanceData> instances = gpuScene.GetInstances();
    const std::span<const glm::vec4> translations = gpuScene.GetTranslations();
    const std::span<const InstanceDrawData> draws = gpuScene.GetDraws();
    REALITY_ASSERT_MSG(slots.size() == scene.meshes.size(), "Not the scene of the last GpuScene::Update");

    const core::Frustum frustum(view.viewProjection);
    const std::uint32_t requiredFlags = view.requiredFlags | GpuInstanceData::kFlagActive;
    for (std::size_t index = 0; index < slots.size(); ++index)
    {
        const std::uint32_t slot = slots[index];
        if (slot == GpuScene::kNoSlot || (instances[slot].flags & requiredFlags) != requiredFlags)
        {
            continue;
        }
        const MeshProxy& proxy = scene.meshes[index];
        const GpuMesh* const mesh = meshes.Find(proxy.mesh);
        REALITY_ASSERT(mesh != nullptr);
        if (mesh == nullptr)
        {
            continue;
        }
        // Nearly every object is opaque, and this is much cheaper than the tests.
        const GpuInstanceData& instance = instances[slot];
        if (std::ranges::none_of(draws.subspan(instance.firstDraw, mesh->submeshes.size()),
                                 [](const InstanceDrawData& draw) { return draw.batch == InstanceDrawData::kNotOpaque; }))
        {
            continue;
        }
        const InstanceBounds bounds = InstanceBounds::From(instance, translations[slot]);
        if (view.isFrustumCulling && !bounds.IsInFrustum(frustum))
        {
            continue;
        }

        const std::uint32_t lodIndex = bounds.ChooseLod(*mesh, instance, view);
        const GpuMesh::Lod& lod = mesh->lods[lodIndex];
        for (std::uint32_t i = 0; i < lod.submeshCount; ++i)
        {
            const InstanceDrawData& data = draws[instance.firstDraw + lod.firstSubmesh + i];
            if (data.batch != InstanceDrawData::kNotOpaque)
            {
                continue;
            }
            const core::MeshSubmesh& submesh = mesh->submeshes[lod.firstSubmesh + i];
            TranslucentDraw& draw = m_draws.emplace_back();
            draw.data = {slot, data.material, mesh->firstLod + lodIndex};
            draw.firstIndex = lod.firstIndex + submesh.m_firstIndex;
            draw.indexCount = submesh.m_indexCount;
            draw.distance = GetDistance(instance, translations[slot], submesh);
            const MaterialInstance material =
                resources.GetMaterials().Find(ProxyMaterials::Get(scene, proxy, submesh.m_materialSlot));
            draw.program = material.program;
            draw.isTwoSided = material.isTwoSided;
            draw.isMirrored = instance.orientation < 0.0f;
        }
    }
    std::ranges::stable_sort(m_draws, std::ranges::greater{}, &TranslucentDraw::distance);
}

} // namespace reality::renderer
