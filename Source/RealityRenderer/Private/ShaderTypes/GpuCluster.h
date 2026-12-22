#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// A core::MeshCluster, where each field is explained: GpuCluster of Shaders/Meshlets/Cluster.hlsli, an element of a
// structured buffer. Ticket 7.5. See MeshTables.
struct GpuCluster
{
    static constexpr std::uint32_t kTriangleCountShift = 8; // Of counts. The first bits are the vertices.

    glm::vec3 boundsCenter{0.0f};
    float boundsRadius = 0.0f;
    glm::vec3 lodCenter{0.0f};
    float lodRadius = 0.0f;

    float lodError = 0.0f;
    std::uint32_t cone = 0; // m_coneAxis and m_coneCutoff: four signed bytes, x in the first one.
    std::uint32_t verticesOffset = 0; // Bytes, in GpuMeshData::clusterBuffer.
    std::uint32_t trianglesOffset = 0; // Bytes, in the same one.

    std::uint32_t counts = 0;
    std::uint32_t submesh = 0;
    std::uint32_t level = 0;
    std::uint32_t reserved0 = 0;
};

static_assert(sizeof(GpuCluster) == 64);

} // namespace reality::renderer
