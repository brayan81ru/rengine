#pragma once

#include <cstdint>

namespace reality::cooker
{

// Options of the hierarchy of clusters of the meshes, from the sys.Cooker.Mesh.Clusters.* CVars (CookSettingsCVars).
struct ClusterSettings
{
    bool isEnabled = true;
    std::uint32_t minTriangles = 1024; // Of LOD 0. Smaller meshes have none: their LODs are enough.
    // Clusters that are simplified together, on average. 4 to 24: the partition may exceed it by a third, and the
    // format allows MeshClusterFormat::kMaxGroupClusters.
    std::uint32_t groupSize = 16;
    float simplifyRatio = 0.5f; // Target triangles of each level relative to the previous one. In (0, 1).
    // A group that keeps more than this part of its triangles is not simplified again: it is a root. In (0, 1).
    float stuckRatio = 0.85f;
    float coneWeight = 0.25f; // 0: clusters as round as possible. 1: with normals as similar as possible.
};

} // namespace reality::cooker
