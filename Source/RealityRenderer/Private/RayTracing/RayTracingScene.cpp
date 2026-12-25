#include "RayTracing/RayTracingScene.h"

#include "Deferred/MeshPipelineVariant.h"
#include "GpuScene/GpuScene.h"
#include "GpuScene/MeshTables.h"
#include "Material/MaterialPrograms.h"
#include "RayTracing/RayTracingView.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/RayTracing/BlasDesc.h>
#include <RealityRHI/RayTracing/BlasPool.h>
#include <RealityRHI/RayTracing/BlasPoolStats.h>
#include <RealityRHI/RayTracing/Tlas.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderer/Scene/SceneAssetUpdates.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <algorithm>
#include <cstddef>
#include <format>
#include <span>
#include <utility>

// A BLAS for each mesh, built once and compacted, and a TLAS built again in each frame. Source: NVIDIA, "Best
// Practices for Using NVIDIA RTX Ray Tracing (Updated)".
namespace reality::renderer
{
namespace
{

// Any other bit will do, so that the rays that look for everything find it.
constexpr std::uint32_t kNotCasterMask = RayTracingView::kAllRays & ~RayTracingView::kCasterRays;

} // namespace

RayTracingScene::RayTracingScene(std::unique_ptr<rhi::BlasPool> pool, std::unique_ptr<rhi::Tlas> tlas) noexcept
    : m_pool(std::move(pool))
    , m_tlas(std::move(tlas))
{
}

RayTracingScene::~RayTracingScene() = default;

std::unique_ptr<RayTracingScene> RayTracingScene::Create(const RendererContext& context)
{
    REALITY_ASSERT(context.isRayTracing);
    std::unique_ptr<rhi::BlasPool> pool = rhi::BlasPool::Create(context.device);
    std::unique_ptr<rhi::Tlas> tlas = pool ? rhi::Tlas::Create(context.device, "Scene TLAS") : nullptr;
    if (!tlas)
    {
        REALITY_LOG(LogRenderer, Error, "The acceleration structures could not be created: there is no ray tracing");
        return nullptr;
    }
    return std::unique_ptr<RayTracingScene>(new RayTracingScene(std::move(pool), std::move(tlas)));
}

void RayTracingScene::ApplyAssets(const SceneAssetUpdates& updates, const MeshTables& meshes)
{
    if (updates.releasedMeshes.empty() && updates.loadedMeshes.empty())
    {
        return;
    }
    for (const core::AssetId id : updates.releasedMeshes)
    {
        const auto found = m_meshes.find(id.m_value);
        if (found != m_meshes.end())
        {
            m_pool->Release(found->second.blas);
            m_meshes.erase(found);
        }
    }

    std::vector<nvrhi::rt::GeometryDesc> geometries;
    for (const core::AssetHandle<core::MeshView>& handle : updates.loadedMeshes)
    {
        const core::AssetId id = handle.GetId();
        const core::MeshView* const view = handle.Get();
        const GpuMesh* const mesh = meshes.Find(id);
        if (view == nullptr || mesh == nullptr)
        {
            continue; // MeshTables has logged it.
        }
        const GpuMesh::Lod& lod = mesh->lods.front();
        geometries.clear();
        for (const core::MeshSubmesh& submesh : std::span(mesh->submeshes).subspan(lod.firstSubmesh, lod.submeshCount))
        {
            nvrhi::rt::GeometryTriangles triangles;
            triangles.vertexBuffer = lod.vertexBuffer;
            triangles.vertexFormat = nvrhi::Format::RGB32_FLOAT; // The positions go first, see GpuLodData.
            triangles.vertexStride = sizeof(core::MeshVertexPosition);
            triangles.vertexCount = view->GetLods().front().m_vertexCount;
            triangles.indexBuffer = meshes.GetIndexBuffer();
            triangles.indexFormat = nvrhi::Format::R32_UINT;
            triangles.indexOffset = std::uint64_t{lod.firstIndex + submesh.m_firstIndex} * sizeof(std::uint32_t);
            triangles.indexCount = submesh.m_indexCount;
            geometries.emplace_back().setTriangles(triangles); // Not opaque: it depends on the instance.
        }
        rhi::BlasDesc desc;
        desc.geometries = geometries;
        desc.debugName = std::format("Mesh {:016x}", id.m_value);
        const rhi::BlasId blas = m_pool->Add(desc);
        if (blas == rhi::BlasId::Invalid)
        {
            REALITY_LOG(LogRenderer, Error, "Mesh {:016x} has no BLAS: the rays will not see it", id.m_value);
            continue;
        }
        m_meshes.insert_or_assign(id.m_value, Mesh{blas, lod.submeshCount});
    }
    m_pool->Submit(); // It logs its failures, and what has not been built has no address.
}

RayTracingScene::Instance RayTracingScene::MakeInstance(const GpuScene& gpuScene, std::uint32_t slot,
                                                        core::AssetId mesh) const
{
    Instance instance{};
    const auto found = m_meshes.find(mesh.m_value);
    if (found == m_meshes.end())
    {
        return instance;
    }
    const GpuInstanceData& data = gpuScene.GetInstances()[slot];
    const glm::vec3 x(data.localToWorld[0]);
    const glm::vec3 y(data.localToWorld[1]);
    const glm::vec3 z(data.localToWorld[2]);
    if (glm::dot(glm::cross(x, y), z) == 0.0f)
    {
        return instance; // Its matrix has no inverse, see rhi::Tlas::Build.
    }

    // The draws of LOD 0 are the first ones.
    bool isOpaque = true;
    bool isVisible = false;
    for (const InstanceDrawData& draw : gpuScene.GetDraws().subspan(data.firstDraw, found->second.submeshCount))
    {
        const bool isBlending = draw.batch == InstanceDrawData::kNotOpaque;
        isVisible = isVisible || !isBlending;
        isOpaque = isOpaque && !isBlending
            && !MeshPipelineVariant::FromIndex(draw.bucket % MeshPipelineVariant::kCount).isMasked;
    }
    if (!isVisible)
    {
        return instance;
    }

    for (int row = 0; row < 3; ++row)
    {
        for (int column = 0; column < 3; ++column)
        {
            instance.desc.transform[row * 4 + column] = data.localToWorld[row][column];
        }
    }
    // Without TriangleFrontCounterclockwise, which inverts the facing: by default, Vulkan takes as front faces those that
    // are clockwise in a left-handed space, so counterclockwise in the right-handed one of the meshes.
    const auto flags = isOpaque ? nvrhi::rt::InstanceFlags::ForceOpaque : nvrhi::rt::InstanceFlags::None;
    instance.desc.instanceID = slot;
    instance.desc.instanceMask =
        (data.flags & GpuInstanceData::kFlagCaster) != 0 ? RayTracingView::kAllRays : kNotCasterMask;
    instance.desc.flags = static_cast<std::uint32_t>(flags);
    instance.blas = found->second.blas;
    instance.firstDraw = data.firstDraw;
    instance.drawCount = found->second.submeshCount;
    return instance;
}

bool RayTracingScene::IsHidden(const GpuScene& gpuScene, const MaterialPrograms& programs, const Instance& instance)
{
    return std::ranges::all_of(
        gpuScene.GetDraws().subspan(instance.firstDraw, instance.drawCount), [&](const InstanceDrawData& draw) {
            return draw.batch == InstanceDrawData::kNotOpaque
                || programs.IsHidden(static_cast<MaterialProgramId>(draw.bucket / MeshPipelineVariant::kCount));
        });
}

rendercore::RdgAccelStructId RayTracingScene::AddBuildPass(rendercore::RenderGraph& graph, const SceneProxy& scene,
                                                           const GpuScene& gpuScene, const MaterialPrograms* programs)
{
    m_pool->Submit(); // Changes the addresses.
    const bool hasHidden = programs != nullptr && programs->HasHidden();

    const std::span<const std::uint32_t> slots = gpuScene.GetProxySlots();
    const std::span<const std::uint8_t> moved = gpuScene.GetMovedProxies();
    const std::span<const glm::vec4> translations = gpuScene.GetTranslations();
    m_slots.resize(gpuScene.GetSlotCount());
    m_instances.clear();
    for (std::size_t proxy = 0; proxy < slots.size(); ++proxy)
    {
        const std::uint32_t slot = slots[proxy];
        if (slot == GpuScene::kNoSlot)
        {
            continue;
        }
        Instance& instance = m_slots[slot];
        if (moved[proxy] != 0)
        {
            instance = MakeInstance(gpuScene, slot, scene.meshes[proxy].mesh);
        }
        const std::uint64_t address = m_pool->GetAddress(instance.blas); // 0 if it is Invalid.
        if (address == 0 || (hasHidden && IsHidden(gpuScene, *programs, instance)))
        {
            continue;
        }
        nvrhi::rt::IndirectInstanceDesc& desc = m_instances.emplace_back(instance.desc);
        const glm::vec4& translation = translations[slot];
        desc.transform[3] = translation.x;
        desc.transform[7] = translation.y;
        desc.transform[11] = translation.z;
        desc.blasDeviceAddress = address;
    }

    if (!m_tlas->Reserve(static_cast<std::uint32_t>(m_instances.size())))
    {
        m_instances.clear();
        return rendercore::RdgAccelStructId::Invalid;
    }
    const rendercore::RdgAccelStructId tlas = graph.ImportAccelStruct("SceneTlas", *m_tlas->Get());
    graph.AddPass("BuildTlas", rendercore::RdgPassKind::Compute)
        .Write(tlas)
        .Flags(rendercore::RdgPassFlags::AutomaticBarriers)
        .Execute([this](const rendercore::RdgPassContext& context) {
            m_tlas->Build(context.GetCommandList(), m_instances);
        });
    return tlas;
}

const rhi::BlasPoolStats& RayTracingScene::GetBlasStats() const noexcept
{
    return m_pool->GetStats();
}

} // namespace reality::renderer
