#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// A core::MeshClusterNode, where each field is explained: GpuClusterNode of Shaders/Meshlets/Cluster.hlsli, an element of
// a structured buffer. Ticket 7.5. See MeshTables.
struct GpuClusterNode
{
    glm::vec3 center{0.0f};
    float radius = 0.0f;
    float maxParentError = 0.0f;
    std::uint32_t firstChild = 0; // In the table of nodes, or of groups, of all the meshes.
    std::uint32_t childCount = 0;
    std::uint32_t isLeaf = 0;
};

static_assert(sizeof(GpuClusterNode) == 32);

} // namespace reality::renderer
