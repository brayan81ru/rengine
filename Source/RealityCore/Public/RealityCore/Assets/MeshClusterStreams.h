#pragma once

#include <RealityCore/Formats/MeshCluster.h>
#include <RealityCore/Formats/MeshClusterGroup.h>
#include <RealityCore/Formats/MeshClusterNode.h>

#include <cstdint>
#include <span>

namespace reality::core
{

// The hierarchy of clusters of a mesh. Does not own it: it is in the file of the MeshView. All are empty if the mesh has
// none, and none if it has.
struct MeshClusterStreams
{
    std::span<const MeshCluster> m_clusters;
    std::span<const MeshClusterGroup> m_groups;
    std::span<const MeshClusterNode> m_nodes; // The first one is the root.

    // The vertices of the clusters, as indices of the vertices of LOD 0: simplification creates none.
    std::span<const std::uint32_t> m_vertices;

    // One for each triangle: three vertices of its cluster, i0 | i1 << 8 | i2 << 16. The last byte is zero.
    std::span<const std::uint32_t> m_triangles;

    std::uint32_t m_nodeDepth = 0; // Levels of m_nodes, with the root. Computed when the file is opened.

    bool IsEmpty() const noexcept { return m_clusters.empty(); }
};

} // namespace reality::core
