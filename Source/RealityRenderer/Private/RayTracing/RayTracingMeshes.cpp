#include "RayTracing/RayTracingMeshes.h"

#include "GpuScene/MeshTables.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/RayTracing/BlasDesc.h>
#include <RealityRHI/RayTracing/BlasPool.h>
#include <RealityRHI/RayTracing/BlasPoolStats.h>
#include <RealityRenderer/Scene/SceneAssetUpdates.h>

#include <format>
#include <span>
#include <utility>
#include <vector>

// Each BLAS is built once and compacted. Source: NVIDIA, "Best Practices for Using NVIDIA RTX Ray Tracing (Updated)".
namespace reality::renderer
{

RayTracingMeshes::RayTracingMeshes(std::unique_ptr<rhi::BlasPool> pool) noexcept
    : m_pool(std::move(pool))
{
}

RayTracingMeshes::~RayTracingMeshes() = default;

std::unique_ptr<RayTracingMeshes> RayTracingMeshes::Create(const RendererContext& context)
{
    REALITY_ASSERT(context.isRayTracing);
    std::unique_ptr<rhi::BlasPool> pool = rhi::BlasPool::Create(context.device);
    if (!pool)
    {
        REALITY_LOG(LogRenderer, Error, "The acceleration structures could not be created: there is no ray tracing");
        return nullptr;
    }
    return std::unique_ptr<RayTracingMeshes>(new RayTracingMeshes(std::move(pool)));
}

void RayTracingMeshes::ApplyAssets(const SceneAssetUpdates& updates, const MeshTables& meshes)
{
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

const RayTracingMeshes::Mesh* RayTracingMeshes::Find(core::AssetId id) const noexcept
{
    const auto found = m_meshes.find(id.m_value);
    return found != m_meshes.end() ? &found->second : nullptr;
}

std::uint64_t RayTracingMeshes::GetAddress(rhi::BlasId blas) const noexcept
{
    return m_pool->GetAddress(blas);
}

const rhi::BlasPoolStats& RayTracingMeshes::GetStats() const noexcept
{
    return m_pool->GetStats();
}

} // namespace reality::renderer
