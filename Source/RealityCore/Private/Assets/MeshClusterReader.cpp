#include "MeshClusterReader.h"

#include <RealityCore/Formats/MeshClusterFormat.h>
#include <RealityCore/Formats/MeshSection.h>

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace reality::core
{
namespace
{

// Errors and radii: finite and not negative.
bool IsLength(float value) noexcept
{
    return std::isfinite(value) && value >= 0.0f;
}

bool IsSphere(const float (&center)[3], float radius) noexcept
{
    return std::isfinite(center[0]) && std::isfinite(center[1]) && std::isfinite(center[2]) && IsLength(radius);
}

// The ranges of vertices and triangles follow one another and cover their sections, and what is in them is inside the
// mesh and inside their cluster.
bool AreValidClusters(const MeshClusterStreams& streams, const MeshLod& lod0) noexcept
{
    std::uint64_t firstVertex = 0;
    std::uint64_t firstTriangle = 0;
    for (const MeshCluster& cluster : streams.m_clusters)
    {
        if (cluster.m_vertexCount < 3 || cluster.m_vertexCount > MeshClusterFormat::kMaxVertices ||
            cluster.m_triangleCount < 1 || cluster.m_triangleCount > MeshClusterFormat::kMaxTriangles ||
            cluster.m_firstVertex != firstVertex || cluster.m_vertexCount > streams.m_vertices.size() - firstVertex ||
            cluster.m_firstTriangle != firstTriangle ||
            cluster.m_triangleCount > streams.m_triangles.size() - firstTriangle ||
            cluster.m_submesh >= lod0.m_submeshCount || cluster.m_reserved != 0 ||
            !IsSphere(cluster.m_boundsCenter, cluster.m_boundsRadius) ||
            !IsSphere(cluster.m_lodCenter, cluster.m_lodRadius) || !IsLength(cluster.m_lodError))
        {
            return false;
        }
        for (const std::uint32_t triangle : streams.m_triangles.subspan(cluster.m_firstTriangle,
                                                                        cluster.m_triangleCount))
        {
            if ((triangle & 0xFF) >= cluster.m_vertexCount || ((triangle >> 8) & 0xFF) >= cluster.m_vertexCount ||
                ((triangle >> 16) & 0xFF) >= cluster.m_vertexCount || (triangle >> 24) != 0)
            {
                return false;
            }
        }
        firstVertex += cluster.m_vertexCount;
        firstTriangle += cluster.m_triangleCount;
    }
    if (firstVertex != streams.m_vertices.size() || firstTriangle != streams.m_triangles.size())
    {
        return false;
    }
    for (const std::uint32_t vertex : streams.m_vertices)
    {
        if (vertex >= lod0.m_vertexCount)
        {
            return false;
        }
    }
    return true;
}

bool AreValidGroups(const MeshClusterStreams& streams) noexcept
{
    std::uint64_t firstCluster = 0;
    for (std::size_t g = 0; g < streams.m_groups.size(); ++g)
    {
        const MeshClusterGroup& group = streams.m_groups[g];
        if (group.m_clusterCount < 1 || group.m_clusterCount > MeshClusterFormat::kMaxGroupClusters ||
            group.m_firstCluster != firstCluster ||
            group.m_clusterCount > streams.m_clusters.size() - firstCluster || group.m_reserved != 0 ||
            !IsSphere(group.m_center, group.m_radius) || !IsLength(group.m_parentError))
        {
            return false;
        }
        for (const MeshCluster& cluster : streams.m_clusters.subspan(group.m_firstCluster, group.m_clusterCount))
        {
            if (cluster.m_group != g)
            {
                return false;
            }
        }
        firstCluster += group.m_clusterCount;
    }
    return firstCluster == streams.m_clusters.size();
}

// Breadth-first order, so there are no cycles: every node but the root is the child of an earlier one.
bool AreValidNodes(const MeshClusterStreams& streams, std::uint32_t& depth) noexcept
{
    std::uint64_t nextNode = 1;
    std::uint64_t nextGroup = 0;
    std::uint64_t levelEnd = 1;
    depth = 1;
    for (std::size_t i = 0; i < streams.m_nodes.size(); ++i)
    {
        const MeshClusterNode& node = streams.m_nodes[i];
        if (i >= nextNode)
        {
            return false; // Not the child of any node.
        }
        if (i == levelEnd)
        {
            ++depth;
            levelEnd = nextNode;
        }
        if (node.m_childCount < 1 || node.m_childCount > MeshClusterFormat::kMaxNodeChildren || node.m_isLeaf > 1 ||
            !IsSphere(node.m_center, node.m_radius) || !IsLength(node.m_maxParentError))
        {
            return false;
        }
        std::uint64_t& next = node.m_isLeaf != 0 ? nextGroup : nextNode;
        const std::size_t count = node.m_isLeaf != 0 ? streams.m_groups.size() : streams.m_nodes.size();
        if (node.m_firstChild != next || node.m_childCount > count - next)
        {
            return false;
        }
        next += node.m_childCount;
    }
    return depth <= MeshClusterFormat::kMaxNodeDepth && nextNode == streams.m_nodes.size() &&
           nextGroup == streams.m_groups.size();
}

} // namespace

bool MeshClusterReader::Read(const AssetContainer& container, const MeshLod& lod0,
                             MeshClusterStreams& streams) noexcept
{
    MeshClusterStreams read;
    read.m_clusters = container.GetArray<MeshCluster>(MeshSection::Clusters);
    read.m_groups = container.GetArray<MeshClusterGroup>(MeshSection::ClusterGroups);
    read.m_nodes = container.GetArray<MeshClusterNode>(MeshSection::ClusterNodes);
    read.m_vertices = container.GetArray<std::uint32_t>(MeshSection::ClusterVertices);
    read.m_triangles = container.GetArray<std::uint32_t>(MeshSection::ClusterTriangles);

    // A section is never empty: all of them or none.
    const bool hasNone = read.m_clusters.empty() && read.m_groups.empty() && read.m_nodes.empty() &&
                         read.m_vertices.empty() && read.m_triangles.empty();
    if (hasNone)
    {
        return true;
    }
    if (read.m_clusters.empty() || read.m_groups.empty() || read.m_nodes.empty() || read.m_vertices.empty() ||
        read.m_triangles.empty() || !AreValidClusters(read, lod0) || !AreValidGroups(read) ||
        !AreValidNodes(read, read.m_nodeDepth))
    {
        return false;
    }
    streams = read;
    return true;
}

} // namespace reality::core
