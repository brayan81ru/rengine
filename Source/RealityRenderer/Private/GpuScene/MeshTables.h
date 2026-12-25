#pragma once

#include "GpuScene/GeometryPool.h"
#include "GpuScene/GpuMesh.h"

#include <RealityCore/Formats/AssetId.h>

#include <nvrhi/nvrhi.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>

namespace reality::core
{
class MeshView;
struct MeshClusterStreams;
}

namespace reality::rhi
{
class ResourceUploader;
}

namespace reality::renderer
{

struct RendererContext;

// The meshes of the assets, by id, in the form that lets the GPU choose what to draw: tables of all of them, and one
// index buffer.
//
// - Indices: all in one buffer, of 32 bits, also those that the file has in 16. So a single command draws meshes that
//   are not the same one. Values still count from the first vertex of their LOD, because the shader reads the vertices.
// - Vertices: a bindless buffer for each LOD, which can be loaded and released on its own (Ticket 20.6).
// - Clusters: their tables, and a bindless buffer for each mesh with their vertices and triangles. Only of the meshes that
//   have them.
//
// Everything is only written by Load, so it is always in the state in which it is read, and the graph does not know it.
//
// Ownership: SceneResources. It gives the bindless indices back when it is destroyed.
// Threads: the Render Thread.
class MeshTables
{
public:
    // nullptr, with the reason logged, if a table could not be created.
    static std::unique_ptr<MeshTables> Create(const RendererContext& context);
    ~MeshTables();

    MeshTables(const MeshTables&) = delete;
    MeshTables& operator=(const MeshTables&) = delete;

    // Creates its buffers and records the copies. id: not there yet (asserted). false, with the reason logged and
    // nothing kept, if one could not be created, such as with streams of 4 GiB or more.
    bool Load(core::AssetId id, const core::MeshView& view, rhi::ResourceUploader& uploader);

    // Does nothing if it is not there, because its creation failed.
    void Release(core::AssetId id);

    // nullptr if it is not there. Valid until it is released.
    const GpuMesh* Find(core::AssetId id) const noexcept;

    std::size_t GetCount() const noexcept { return m_meshes.size(); }

    // The largest GpuMesh::nodeDepth: the passes that the traversal needs. 0 if no mesh has clusters.
    std::uint32_t GetMaxNodeDepth() const noexcept { return m_maxNodeDepth; }

    // R32_UINT, always in the IndexBuffer state. With RendererContext::isRayTracing it is also a structured buffer, always in
    // IndexBuffer | ShaderResource, for the hits of the rays: see RayTracingView. Like the tables, it changes when it grows:
    // ask for it in every frame.
    nvrhi::IBuffer* GetIndexBuffer() const noexcept { return m_indices->Get(); }

    // Structured, always in the ShaderResource state.
    nvrhi::IBuffer* GetMeshTable() const noexcept { return m_meshTable->Get(); } // GpuMeshData.
    nvrhi::IBuffer* GetLodTable() const noexcept { return m_lodTable->Get(); } // GpuLodData.
    nvrhi::IBuffer* GetClusterTable() const noexcept { return m_clusterTable->Get(); } // GpuCluster.
    nvrhi::IBuffer* GetGroupTable() const noexcept { return m_groupTable->Get(); } // GpuClusterGroup.
    nvrhi::IBuffer* GetNodeTable() const noexcept { return m_nodeTable->Get(); } // GpuClusterNode.

private:
    explicit MeshTables(const RendererContext& context) noexcept;

    // Fills what GpuMesh has of the clusters: nothing if there are none. false, with the reason logged, if something
    // failed; ReleaseContents gives back what there is.
    bool LoadClusters(core::AssetId id, const core::MeshClusterStreams& streams, rhi::ResourceUploader& uploader,
                      GpuMesh& mesh);

    // Whatever the mesh has: also one that could not be loaded completely.
    void ReleaseContents(const GpuMesh& mesh);

    const RendererContext& m_context;
    // Filled by Create: an object that exists has all of them.
    std::unique_ptr<GeometryPool> m_indices;
    std::unique_ptr<GeometryPool> m_meshTable;
    std::unique_ptr<GeometryPool> m_lodTable;
    std::unique_ptr<GeometryPool> m_clusterTable;
    std::unique_ptr<GeometryPool> m_groupTable;
    std::unique_ptr<GeometryPool> m_nodeTable;
    std::unordered_map<std::uint64_t, GpuMesh> m_meshes; // By the value of the id.
    std::uint32_t m_maxNodeDepth = 0;
};

} // namespace reality::renderer
