#include <Meshlet/ClusterSplitter.h>

#include <Meshlet/SphereBounds.h>

#include <RealityCore/Formats/MeshClusterFormat.h>

#include <meshoptimizer.h>

#include <algorithm>

namespace reality::cooker
{

ClusterSplitter::ClusterSplitter(std::span<const float> positions, float coneWeight)
    : m_positions(positions)
    , m_coneWeight(coneWeight)
    , m_mesh(positions.size() / 3)
{
}

void ClusterSplitter::Split(std::span<const std::uint32_t> indices, std::vector<PendingCluster>& clusters)
{
    constexpr std::size_t kMaxVertices = core::MeshClusterFormat::kMaxVertices;
    constexpr std::size_t kMaxTriangles = core::MeshClusterFormat::kMaxTriangles;

    m_mesh.Load(indices, m_positions);
    const std::vector<std::uint32_t>& local = m_mesh.GetIndices();
    const std::size_t vertexCount = m_mesh.GetVertices().size();
    const std::size_t bound = meshopt_buildMeshletsBound(local.size(), kMaxVertices, kMaxTriangles);
    std::vector<meshopt_Meshlet> meshlets(bound);
    std::vector<std::uint32_t> vertices(local.size());
    std::vector<std::uint8_t> triangles(local.size());
    meshlets.resize(meshopt_buildMeshlets(meshlets.data(), vertices.data(), triangles.data(), local.data(),
                                          local.size(), m_mesh.GetPositions().data(), vertexCount, 3 * sizeof(float),
                                          kMaxVertices, kMaxTriangles, m_coneWeight));

    std::vector<Sphere> points;
    for (const meshopt_Meshlet& meshlet : meshlets)
    {
        std::uint32_t* const first = vertices.data() + meshlet.vertex_offset;
        std::uint8_t* const corners = triangles.data() + meshlet.triangle_offset;
        meshopt_optimizeMeshlet(first, corners, meshlet.triangle_count, meshlet.vertex_count);
        const meshopt_Bounds bounds =
            meshopt_computeMeshletBounds(first, corners, meshlet.triangle_count, m_mesh.GetPositions().data(),
                                         vertexCount, 3 * sizeof(float));

        PendingCluster& pending = clusters.emplace_back();
        points.clear();
        for (std::uint32_t i = 0; i < meshlet.vertex_count; ++i)
        {
            const std::uint32_t vertex = m_mesh.GetVertices()[first[i]];
            pending.vertices.push_back(vertex);
            Sphere& point = points.emplace_back();
            std::copy_n(m_positions.data() + std::size_t{vertex} * 3, 3, point.center);
        }
        pending.triangles.assign(corners, corners + std::size_t{meshlet.triangle_count} * 3);

        core::MeshCluster& cluster = pending.cluster;
        std::copy_n(bounds.center, 3, cluster.m_boundsCenter);
        // Not smaller than that of meshoptimizer, with which the cone test is conservative.
        cluster.m_boundsRadius = std::max(bounds.radius, SphereBounds::RadiusAround(cluster.m_boundsCenter, points));
        std::copy_n(cluster.m_boundsCenter, 3, cluster.m_lodCenter);
        cluster.m_lodRadius = cluster.m_boundsRadius;
        std::copy_n(bounds.cone_axis_s8, 3, cluster.m_coneAxis);
        cluster.m_coneCutoff = bounds.cone_cutoff_s8;
        cluster.m_vertexCount = static_cast<std::uint8_t>(meshlet.vertex_count);
        cluster.m_triangleCount = static_cast<std::uint8_t>(meshlet.triangle_count);
    }
}

} // namespace reality::cooker
