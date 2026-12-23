#include <Meshlet/ClusterHierarchy.h>

#include <Meshlet/SphereBounds.h>

#include <RealityCore/Formats/MeshClusterFormat.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <tuple>
#include <utility>

namespace reality::cooker
{

namespace
{

constexpr std::size_t kMaxChildren = core::MeshClusterFormat::kMaxNodeChildren;

// Ten bits of each axis interleaved: nearby values are, mostly, nearby in space.
std::uint32_t Morton(const float (&point)[3], const float (&low)[3], const float (&high)[3]) noexcept
{
    std::uint32_t code = 0;
    for (int axis = 0; axis < 3; ++axis)
    {
        const double size = static_cast<double>(high[axis]) - static_cast<double>(low[axis]);
        const double offset = static_cast<double>(point[axis]) - static_cast<double>(low[axis]);
        const auto cell = size > 0.0 ? static_cast<std::uint32_t>(offset / size * 1023.0) : 0u;
        for (int bit = 0; bit < 10; ++bit)
        {
            code |= ((cell >> bit) & 1u) << (bit * 3 + axis);
        }
    }
    return code;
}

// Groups of one level of detail together, so that a node can be discarded by its error; then by place.
void SortGroups(ClusterMesh& mesh)
{
    float low[3] = {};
    float high[3] = {};
    std::copy_n(mesh.groups.front().m_center, 3, low);
    std::copy_n(mesh.groups.front().m_center, 3, high);
    for (const core::MeshClusterGroup& group : mesh.groups)
    {
        for (int axis = 0; axis < 3; ++axis)
        {
            low[axis] = std::min(low[axis], group.m_center[axis]);
            high[axis] = std::max(high[axis], group.m_center[axis]);
        }
    }
    std::vector<std::pair<std::uint16_t, std::uint32_t>> keys;
    for (const core::MeshClusterGroup& group : mesh.groups)
    {
        keys.emplace_back(mesh.clusters[group.m_firstCluster].m_level, Morton(group.m_center, low, high));
    }
    std::vector<std::size_t> order(mesh.groups.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::sort(order.begin(), order.end(), [&keys](std::size_t a, std::size_t b) {
        return std::tie(keys[a], a) < std::tie(keys[b], b);
    });

    ClusterMesh sorted;
    for (const std::size_t index : order)
    {
        core::MeshClusterGroup group = mesh.groups[index];
        const std::uint32_t first = group.m_firstCluster;
        group.m_firstCluster = static_cast<std::uint32_t>(sorted.clusters.size());
        for (std::uint32_t c = first; c < first + group.m_clusterCount; ++c)
        {
            core::MeshCluster cluster = mesh.clusters[c];
            const auto vertices = mesh.vertices.begin() + cluster.m_firstVertex;
            const auto triangles = mesh.triangles.begin() + std::ptrdiff_t{cluster.m_firstTriangle} * 3;
            cluster.m_firstVertex = static_cast<std::uint32_t>(sorted.vertices.size());
            cluster.m_firstTriangle = static_cast<std::uint32_t>(sorted.triangles.size() / 3);
            cluster.m_group = static_cast<std::uint32_t>(sorted.groups.size());
            sorted.vertices.insert(sorted.vertices.end(), vertices, vertices + cluster.m_vertexCount);
            sorted.triangles.insert(sorted.triangles.end(), triangles,
                                    triangles + std::ptrdiff_t{cluster.m_triangleCount} * 3);
            sorted.clusters.push_back(cluster);
        }
        sorted.groups.push_back(group);
    }
    mesh = std::move(sorted);
}

// The node over these children, which start at firstChild in their own list.
core::MeshClusterNode MakeNode(const std::vector<Sphere>& spheres, float maxParentError, std::size_t firstChild,
                               bool isLeaf)
{
    const Sphere sphere = SphereBounds::Enclose(spheres);
    core::MeshClusterNode node;
    std::copy_n(sphere.center, 3, node.m_center);
    node.m_radius = sphere.radius;
    node.m_maxParentError = maxParentError;
    node.m_firstChild = static_cast<std::uint32_t>(firstChild);
    node.m_childCount = static_cast<std::uint32_t>(spheres.size());
    node.m_isLeaf = isLeaf ? 1 : 0;
    return node;
}

template <class Child>
Sphere SphereOf(const Child& child) noexcept
{
    Sphere sphere;
    std::copy_n(child.m_center, 3, sphere.center);
    sphere.radius = child.m_radius;
    return sphere;
}

std::vector<core::MeshClusterNode> MakeLeaves(const ClusterMesh& mesh)
{
    std::vector<core::MeshClusterNode> leaves;
    std::vector<Sphere> spheres;
    float error = 0.0f;
    std::size_t first = 0;
    for (std::size_t i = 0; i < mesh.groups.size(); ++i)
    {
        const core::MeshClusterGroup& group = mesh.groups[i];
        spheres.push_back(SphereOf(group));
        error = std::max(error, group.m_parentError);
        const std::uint16_t level = mesh.clusters[group.m_firstCluster].m_level;
        const bool isLast = i + 1 == mesh.groups.size() ||
                            mesh.clusters[mesh.groups[i + 1].m_firstCluster].m_level != level;
        if (isLast || spheres.size() == kMaxChildren)
        {
            leaves.push_back(MakeNode(spheres, error, first, true));
            spheres.clear();
            error = 0.0f;
            first = i + 1;
        }
    }
    return leaves;
}

std::vector<core::MeshClusterNode> MakeParents(const std::vector<core::MeshClusterNode>& children)
{
    std::vector<core::MeshClusterNode> parents;
    std::vector<Sphere> spheres;
    for (std::size_t first = 0; first < children.size(); first += kMaxChildren)
    {
        spheres.clear();
        float error = 0.0f;
        for (std::size_t i = first; i < std::min(first + kMaxChildren, children.size()); ++i)
        {
            spheres.push_back(SphereOf(children[i]));
            error = std::max(error, children[i].m_maxParentError);
        }
        parents.push_back(MakeNode(spheres, error, first, false));
    }
    return parents;
}

} // namespace

bool ClusterHierarchy::Build(ClusterMesh& mesh)
{
    SortGroups(mesh);

    std::vector<std::vector<core::MeshClusterNode>> layers{MakeLeaves(mesh)}; // From the leaves to the root.
    while (layers.back().size() > 1)
    {
        layers.push_back(MakeParents(layers.back()));
    }
    if (layers.size() > core::MeshClusterFormat::kMaxNodeDepth)
    {
        return false;
    }

    // Breadth-first: the layers from the root, each one after its parents.
    mesh.nodes.clear();
    for (std::size_t layer = layers.size(); layer-- > 0;)
    {
        const std::size_t childLayer = mesh.nodes.size() + layers[layer].size();
        for (core::MeshClusterNode node : layers[layer])
        {
            if (node.m_isLeaf == 0)
            {
                node.m_firstChild += static_cast<std::uint32_t>(childLayer);
            }
            mesh.nodes.push_back(node);
        }
    }
    return true;
}

} // namespace reality::cooker
