#pragma once

#include <Meshlet/LocalMesh.h>
#include <Meshlet/PendingCluster.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reality::cooker
{

// Splits triangles in clusters within the limits of core::MeshClusterFormat, with their bounds and cones.
class ClusterSplitter
{
public:
    // positions: three floats for each vertex of the mesh; must outlive the splitter.
    ClusterSplitter(std::span<const float> positions, float coneWeight);

    // Appends the clusters of these triangles. Their level of detail values are those of level 0: the sphere of their
    // bounds and no error.
    void Split(std::span<const std::uint32_t> indices, std::vector<PendingCluster>& clusters);

private:
    std::span<const float> m_positions;
    float m_coneWeight;
    LocalMesh m_mesh;
};

} // namespace reality::cooker
