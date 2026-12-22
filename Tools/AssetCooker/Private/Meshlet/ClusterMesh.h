#pragma once

#include <RealityCore/Formats/MeshCluster.h>
#include <RealityCore/Formats/MeshClusterGroup.h>
#include <RealityCore/Formats/MeshClusterNode.h>

#include <cstdint>
#include <vector>

namespace reality::cooker
{

// The hierarchy of clusters of a mesh, exactly as the sections of the .rmesh: see docs/formats/rmesh.md. Empty if the
// mesh has none.
struct ClusterMesh
{
    std::vector<core::MeshCluster> clusters;
    std::vector<core::MeshClusterGroup> groups;
    std::vector<core::MeshClusterNode> nodes; // The root first.
    std::vector<std::uint32_t> vertices; // Of LOD 0, of each cluster.
    std::vector<std::uint8_t> triangles; // Three for each one: places in the vertices of its cluster.

    bool IsEmpty() const noexcept { return clusters.empty(); }
};

} // namespace reality::cooker
