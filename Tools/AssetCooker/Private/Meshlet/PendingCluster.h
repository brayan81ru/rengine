#pragma once

#include <RealityCore/Formats/MeshCluster.h>

#include <cstdint>
#include <vector>

namespace reality::cooker
{

// A cluster that is not yet in its group. Its m_firstVertex, m_firstTriangle and m_group are not set.
struct PendingCluster
{
    core::MeshCluster cluster;
    std::vector<std::uint32_t> vertices; // Of the whole mesh.
    std::vector<std::uint8_t> triangles; // Three for each one: places in vertices.
};

} // namespace reality::cooker
