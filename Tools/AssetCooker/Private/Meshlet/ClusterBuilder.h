#pragma once

#include <Cook/ClusterSettings.h>
#include <Meshlet/ClusterMesh.h>
#include <Mesh/LodData.h>

namespace reality::cooker
{

// Splits a mesh in clusters and makes, from them, others that are less detailed, until they cannot be simplified. A
// renderer can then mix the levels, each part with its own, without cracks.
//
// For each submesh on its own, because a cluster has only one material:
//   1. Level 0: clusters of its triangles.
//   2. Groups of neighboring clusters. The vertices of the border of each group are locked, by position: also those that
//      two groups have with different normals or UVs.
//   3. Each group is simplified, as a whole, and split again in clusters of the next level. Their m_lodCenter,
//      m_lodRadius and m_lodError are copied, bit by bit, from the group. Its error is not smaller than those of its
//      clusters, and its sphere contains theirs.
//   4. Again from 2 with the new clusters, in other groups: the borders that were locked no longer are. A group that is
//      stuck, or the only cluster that is left, ends with MeshClusterFormat::kRootError.
//
// The vertices that two submeshes share by position are always locked: otherwise there would be cracks between them.
// The vertices are always those of LOD 0: no level adds any.
//
// Sources: Karis, Stubbe and Wihlidal, "A Deep Dive into Nanite Virtualized Geometry", SIGGRAPH 2021; meshoptimizer,
// demo/clusterlod.h (MIT). Whoever adapts code of it registers it in third_party/NOTICES.md.
class ClusterBuilder
{
public:
    ClusterBuilder() = delete;

    // lod0: after LodGenerator, which decides the order of its vertices. The result includes the nodes, of
    // ClusterHierarchy, and is the same for the same input. Empty if the settings say so, or if the mesh has fewer than
    // minTriangles.
    static ClusterMesh Build(const LodData& lod0, const ClusterSettings& settings);
};

} // namespace reality::cooker
