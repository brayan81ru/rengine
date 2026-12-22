#pragma once

#include <cstdint>

namespace reality::renderer
{

// A piece of the mesh of an instance, in the queues of ClusterCulling and in the list of what is drawn:
// ClusterWorkItem of Shaders/Meshlets/ClusterQueue.hlsli, an element of a structured buffer. Ticket 7.5.
struct ClusterWorkItem
{
    std::uint32_t instance = 0; // Of GpuInstanceData.
    std::uint32_t element = 0; // Of GpuClusterNode or GpuCluster, depending on the list.
};

static_assert(sizeof(ClusterWorkItem) == 8);

} // namespace reality::renderer
