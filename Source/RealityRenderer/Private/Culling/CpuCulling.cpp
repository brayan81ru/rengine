#include "Culling/CpuCulling.h"

#include "Culling/CullingView.h"
#include "Culling/LodMetric.h"
#include "GpuScene/GpuScene.h"
#include "GpuScene/MeshTables.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Formats/MeshFormat.h>
#include <RealityCore/Math/Frustum.h>
#include <RealityRenderer/Scene/SceneProxy.h>
#include <ShaderLayouts/GBuffer/Mesh.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::GBuffer::Mesh::VisibleDraw::Matches<VisibleDraw>());

// Elements at the start: the buffers double when they are full.
constexpr std::uint32_t kInitialCommandCapacity = 1024;
constexpr std::uint32_t kInitialVisibleCapacity = 4096;

// The bounds of an instance relative to the camera: a box with the axes of the world.
struct RelativeBounds
{
    glm::vec3 center{0.0f};
    glm::vec3 extents{0.0f};
};

RelativeBounds GetBounds(const GpuInstanceData& instance, const glm::vec4& translation) noexcept
{
    RelativeBounds bounds;
    for (int row = 0; row < 3; ++row)
    {
        const glm::vec3 axes(instance.localToWorld[row]);
        bounds.center[row] = glm::dot(axes, instance.boundsCenter) + translation[row];
        bounds.extents[row] = glm::dot(glm::abs(axes), instance.boundsExtents);
    }
    return bounds;
}

// The corner furthest along the normal of each plane, as core::Frustum::Intersects.
bool IsInFrustum(const core::Frustum& frustum, const RelativeBounds& bounds) noexcept
{
    return std::ranges::all_of(frustum.GetPlanes(), [&](const glm::vec4& plane) {
        const glm::vec3 normal(plane);
        return glm::dot(normal, bounds.center) + glm::dot(glm::abs(normal), bounds.extents) + plane.w >= 0.0f;
    });
}

std::uint32_t ChooseLod(const GpuMesh& mesh, const GpuInstanceData& instance, const RelativeBounds& bounds,
                        const CullingView& view) noexcept
{
    const std::size_t count = std::min<std::size_t>(mesh.lods.size(), core::MeshFormat::kMaxLodCount);
    if (view.forcedLod >= 0)
    {
        return static_cast<std::uint32_t>(std::min(static_cast<std::size_t>(view.forcedLod), count - 1));
    }
    std::array<float, core::MeshFormat::kMaxLodCount> errors{};
    for (std::size_t i = 0; i < count; ++i)
    {
        errors[i] = mesh.lods[i].error;
    }
    const float radius = glm::length(instance.boundsExtents) * instance.maxScale;
    const float distance = LodMetric::GetDistance(bounds.center, radius, view.minDistance);
    return LodMetric::SelectLod(std::span(errors).first(count), instance.maxScale, view.errorScale, distance);
}

} // namespace

std::unique_ptr<CpuCulling> CpuCulling::Create(const RendererContext& context)
{
    std::unique_ptr<CpuCulling> culling(new CpuCulling());
    culling->m_commandBuffer =
        DynamicBuffer::Create(context, "Draw commands", sizeof(nvrhi::DrawIndexedIndirectArguments),
                              kInitialCommandCapacity, true);
    culling->m_visibleBuffer =
        DynamicBuffer::Create(context, "Visible draws", sizeof(VisibleDraw), kInitialVisibleCapacity);
    return culling->m_commandBuffer && culling->m_visibleBuffer ? std::move(culling) : nullptr;
}

void CpuCulling::Run(const SceneProxy& scene, const GpuScene& gpuScene, const MeshTables& meshes,
                     const CullingView& view)
{
    const DrawBatches& batches = gpuScene.GetBatches();
    m_commands.assign(batches.GetCommands().begin(), batches.GetCommands().end());
    m_visibleDraws.resize(batches.GetVisibleCapacity());
    m_counters = {};

    const std::span<const std::uint32_t> slots = gpuScene.GetProxySlots();
    const std::span<const GpuInstanceData> instances = gpuScene.GetInstances();
    const std::span<const glm::vec4> translations = gpuScene.GetTranslations();
    const std::span<const InstanceDrawData> draws = gpuScene.GetDraws();
    const std::span<const std::uint32_t> commandIndices = batches.GetCommandIndices();
    REALITY_ASSERT_MSG(slots.size() == scene.meshes.size(), "Not the scene of the last GpuScene::Update");

    const core::Frustum frustum(view.viewProjection);
    const std::uint32_t requiredFlags = view.requiredFlags | GpuInstanceData::kFlagActive;
    for (std::size_t proxy = 0; proxy < slots.size(); ++proxy)
    {
        const std::uint32_t slot = slots[proxy];
        if (slot == GpuScene::kNoSlot || (instances[slot].flags & requiredFlags) != requiredFlags)
        {
            continue;
        }
        const GpuInstanceData& instance = instances[slot];
        ++m_counters.instances;
        const RelativeBounds bounds = GetBounds(instance, translations[slot]);
        if (view.isFrustumCulling && !IsInFrustum(frustum, bounds))
        {
            ++m_counters.frustumCulledInstances;
            continue;
        }
        ++m_counters.visibleInstances;

        const GpuMesh* const mesh = meshes.Find(scene.meshes[proxy].mesh);
        REALITY_ASSERT(mesh != nullptr);
        if (mesh == nullptr)
        {
            continue;
        }
        const std::uint32_t lodIndex = ChooseLod(*mesh, instance, bounds, view);
        const GpuMesh::Lod& lod = mesh->lods[lodIndex];
        for (std::uint32_t submesh = 0; submesh < lod.submeshCount; ++submesh)
        {
            const InstanceDrawData& draw = draws[instance.firstDraw + lod.firstSubmesh + submesh];
            if (draw.batch == InstanceDrawData::kNotOpaque)
            {
                continue;
            }
            const std::uint32_t commandIndex = commandIndices[draw.batch];
            nvrhi::DrawIndexedIndirectArguments& command = m_commands[commandIndex];
            // The ranges follow one another, in the order of the commands.
            const std::size_t end = commandIndex + 1 < m_commands.size()
                ? m_commands[commandIndex + 1].startInstanceLocation
                : m_visibleDraws.size();
            const std::size_t place = std::size_t{command.startInstanceLocation} + command.instanceCount;
            REALITY_ASSERT(place < end);
            if (place >= end)
            {
                ++m_counters.droppedItems;
                continue;
            }
            m_visibleDraws[place] = {slot, draw.material, mesh->firstLod + lodIndex};
            ++command.instanceCount;
            m_counters.triangles += command.indexCount / 3;
        }
    }
}

InstanceDrawLists CpuCulling::AddUploadPasses(rendercore::RenderGraph& graph)
{
    InstanceDrawLists lists;
    if (std::ranges::all_of(m_commands, [](const auto& command) { return command.instanceCount == 0; }))
    {
        return lists;
    }
    lists.visibleDraws = m_visibleBuffer->AddUploadPass(graph, std::as_bytes(std::span(m_visibleDraws)));
    lists.commands = m_commandBuffer->AddUploadPass(graph, std::as_bytes(std::span(m_commands)));
    if (lists.visibleDraws == rendercore::RdgBufferId::Invalid || lists.commands == rendercore::RdgBufferId::Invalid)
    {
        return {}; // One of them could not grow: draw nothing.
    }
    return lists;
}

} // namespace reality::renderer
