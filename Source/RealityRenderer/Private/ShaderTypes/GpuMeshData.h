#pragma once

#include <cstdint>

namespace reality::renderer
{

// A mesh in the tables of MeshTables: GpuMeshData of Shaders/Scene/MeshTables.hlsli, an element of a structured buffer.
struct GpuMeshData
{
    static constexpr std::uint32_t kNoClusters = 0xFFFFFFFF;

    std::uint32_t firstLod = 0; // Of GpuLodData. From the most to the least detailed.
    std::uint32_t lodCount = 0;
    std::uint32_t firstNode = kNoClusters; // Of GpuClusterNode: the root.
    // rhi::BindlessBufferIndex of the vertices and triangles of the clusters: ClusterVertices of the file and, behind,
    // ClusterTriangles. 0 without clusters.
    std::uint32_t clusterBuffer = 0;
};

static_assert(sizeof(GpuMeshData) == 16);

} // namespace reality::renderer
