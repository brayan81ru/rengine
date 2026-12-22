#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// A core::MeshClusterGroup, where each field is explained: GpuClusterGroup of Shaders/Meshlets/Cluster.hlsli, an element
// of a structured buffer. Ticket 7.5. See MeshTables.
struct GpuClusterGroup
{
    glm::vec3 center{0.0f};
    float radius = 0.0f;
    float parentError = 0.0f;
    std::uint32_t firstCluster = 0; // In the table of all the meshes.
    std::uint32_t clusterCount = 0;
    std::uint32_t reserved0 = 0;
};

static_assert(sizeof(GpuClusterGroup) == 32);

} // namespace reality::renderer
