#pragma once

#include <Meshlet/ClusterMesh.h>

namespace reality::cooker
{

// The tree with which a renderer finds the groups that it needs without going through all of them. The groups are of all
// the levels and submeshes of the mesh: what a node knows is the largest m_parentError below it, and a sphere around the
// ones of its children. If that error is acceptable from the camera, everything below is too detailed.
//
// Source: Karis, Stubbe and Wihlidal, "A Deep Dive into Nanite Virtualized Geometry", SIGGRAPH 2021.
class ClusterHierarchy
{
public:
    ClusterHierarchy() = delete;

    // Replaces mesh.nodes, breadth-first and with up to MeshClusterFormat::kMaxNodeChildren children. The groups, not
    // empty, change their order so that those of a leaf are consecutive, and so do the clusters, with their m_group.
    // false if it would be deeper than MeshClusterFormat::kMaxNodeDepth: the mesh goes without clusters, with a warning.
    static bool Build(ClusterMesh& mesh);
};

} // namespace reality::cooker
