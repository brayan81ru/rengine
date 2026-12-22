#pragma once

#include "GpuScene/GpuMeshRange.h"

#include <RealityCore/Formats/MeshSubmesh.h>
#include <RealityRHI/Bindless/BindlessBufferIndex.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <vector>

namespace reality::renderer
{

// What the CPU keeps of a mesh that is in the GPU. The rest is in the tables of MeshTables, which owns it.
struct GpuMesh
{
    struct Lod
    {
        std::uint32_t firstIndex = 0; // In MeshTables::GetIndexBuffer, to add to MeshSubmesh::m_firstIndex.
        std::uint32_t indexCount = 0;
        float error = 0.0f; // core::MeshLod::m_error.
        std::uint32_t firstSubmesh = 0; // In submeshes.
        std::uint32_t submeshCount = 0;

        nvrhi::BufferHandle vertexBuffer; // All the streams, see GpuLodData. Always in the ShaderResource state.
        rhi::BindlessBufferIndex vertexBufferIndex = rhi::BindlessBufferIndex::Invalid;
    };

    std::uint32_t index = 0; // Of GpuMeshData.
    std::uint32_t firstLod = 0; // Of GpuLodData.
    std::vector<Lod> lods; // From the most to the least detailed. Not empty.
    std::vector<core::MeshSubmesh> submeshes; // Of all the LODs, in their order.

    // The hierarchy of clusters, in the tables. Empty ranges if the mesh has none.
    GpuMeshRange clusters;
    GpuMeshRange groups;
    GpuMeshRange nodes;
    std::uint32_t nodeDepth = 0; // core::MeshClusterStreams::m_nodeDepth.
    nvrhi::BufferHandle clusterBuffer; // See GpuMeshData::clusterBuffer. Always in the ShaderResource state.
    rhi::BindlessBufferIndex clusterBufferIndex = rhi::BindlessBufferIndex::Invalid;

    bool HasClusters() const noexcept { return nodes.count != 0; }
};

} // namespace reality::renderer
