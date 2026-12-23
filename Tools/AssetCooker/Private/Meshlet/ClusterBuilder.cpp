#include <Meshlet/ClusterBuilder.h>

#include <Meshlet/ClusterHierarchy.h>
#include <Meshlet/ClusterSplitter.h>
#include <Meshlet/LocalMesh.h>
#include <Meshlet/SphereBounds.h>

#include <RealityCore/Formats/MeshClusterFormat.h>

#include <meshoptimizer.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>

namespace reality::cooker
{

namespace
{

constexpr float kRootError = core::MeshClusterFormat::kRootError;
constexpr std::uint32_t kNone = std::numeric_limits<std::uint32_t>::max();

// The indices in the whole mesh of the triangles of these clusters.
std::vector<std::uint32_t> Triangles(const std::vector<PendingCluster>& clusters,
                                     const std::vector<std::size_t>& members)
{
    std::vector<std::uint32_t> indices;
    for (const std::size_t member : members)
    {
        for (const std::uint8_t corner : clusters[member].triangles)
        {
            indices.push_back(clusters[member].vertices[corner]);
        }
    }
    return indices;
}

// The state of the build of a mesh. A "position" is the first vertex with those three coordinates.
class HierarchicalSimplification
{
public:
    HierarchicalSimplification(const LodData& lod0, const ClusterSettings& settings)
        : m_lod0(lod0)
        , m_settings(settings)
        , m_positions(CopyPositions(lod0))
        , m_positionOf(lod0.vertices.size())
        , m_frozen(lod0.vertices.size(), 0)
        , m_groupOf(lod0.vertices.size(), kNone)
        , m_shared(lod0.vertices.size(), 0)
        , m_splitter(m_positions, settings.coneWeight)
        , m_local(lod0.vertices.size())
    {
        meshopt_generatePositionRemap(m_positionOf.data(), m_positions.data(), lod0.vertices.size(),
                                      3 * sizeof(float));
        FreezeSubmeshBorders();
    }

    ClusterMesh Run()
    {
        for (std::size_t submesh = 0; submesh < m_lod0.submeshes.size(); ++submesh)
        {
            AddSubmesh(static_cast<std::uint32_t>(submesh));
        }
        return std::move(m_mesh);
    }

private:
    static std::vector<float> CopyPositions(const LodData& lod)
    {
        std::vector<float> positions;
        positions.reserve(lod.vertices.size() * 3);
        for (const MeshVertex& vertex : lod.vertices)
        {
            for (const float value : vertex.position.m_position)
            {
                positions.push_back(value + 0.0f); // -0 becomes +0: they are the same position.
            }
        }
        return positions;
    }

    // Each submesh is simplified on its own: moving what two of them share would open cracks.
    void FreezeSubmeshBorders()
    {
        std::vector<std::uint32_t> owner(m_frozen.size(), kNone);
        for (std::size_t s = 0; s < m_lod0.submeshes.size(); ++s)
        {
            for (const std::uint32_t index : m_lod0.submeshes[s].indices)
            {
                const std::uint32_t position = m_positionOf[index];
                if (owner[position] == kNone)
                {
                    owner[position] = static_cast<std::uint32_t>(s);
                }
                else if (owner[position] != s)
                {
                    m_frozen[position] = 1;
                }
            }
        }
    }

    void AddSubmesh(std::uint32_t submesh)
    {
        std::vector<PendingCluster> pending;
        m_splitter.Split(m_lod0.submeshes[submesh].indices, pending);
        for (PendingCluster& cluster : pending)
        {
            cluster.cluster.m_submesh = submesh;
        }
        // Each level has fewer triangles than the previous one, so this ends.
        for (std::uint16_t level = 0; !pending.empty(); ++level)
        {
            const std::vector<std::vector<std::size_t>> groups = Partition(pending);
            FindSharedPositions(pending, groups);
            std::vector<PendingCluster> next;
            for (const std::vector<std::size_t>& members : groups)
            {
                AddGroup(pending, members, pending.size() > 1, level, next);
            }
            pending = std::move(next);
        }
    }

    // Neighboring clusters, by their places in the vector.
    std::vector<std::vector<std::size_t>> Partition(const std::vector<PendingCluster>& clusters) const
    {
        std::vector<std::uint32_t> indices;
        std::vector<std::uint32_t> counts;
        std::vector<std::uint32_t> positions;
        for (const PendingCluster& cluster : clusters)
        {
            positions.clear();
            for (const std::uint32_t vertex : cluster.vertices)
            {
                positions.push_back(m_positionOf[vertex]);
            }
            std::sort(positions.begin(), positions.end());
            positions.erase(std::unique(positions.begin(), positions.end()), positions.end());
            indices.insert(indices.end(), positions.begin(), positions.end());
            counts.push_back(static_cast<std::uint32_t>(positions.size()));
        }
        std::vector<std::uint32_t> partition(clusters.size());
        const std::size_t count = meshopt_partitionClusters(
            partition.data(), indices.data(), indices.size(), counts.data(), counts.size(), m_positions.data(),
            m_lod0.vertices.size(), 3 * sizeof(float), m_settings.groupSize);

        std::vector<std::vector<std::size_t>> groups(count);
        for (std::size_t i = 0; i < partition.size(); ++i)
        {
            groups[partition[i]].push_back(i);
        }
        // The partition may not exceed the format with a valid groupSize; split if it ever did.
        constexpr std::size_t kMaxSize = core::MeshClusterFormat::kMaxGroupClusters;
        for (std::size_t i = 0; i < groups.size(); ++i)
        {
            if (groups[i].size() > kMaxSize)
            {
                groups.emplace_back(groups[i].begin() + kMaxSize, groups[i].end());
                groups[i].resize(kMaxSize);
            }
        }
        std::erase_if(groups, [](const std::vector<std::size_t>& group) { return group.empty(); });
        return groups;
    }

    // Marks the positions that two groups of this level use: the borders between them.
    void FindSharedPositions(const std::vector<PendingCluster>& clusters,
                             const std::vector<std::vector<std::size_t>>& groups)
    {
        std::fill(m_groupOf.begin(), m_groupOf.end(), kNone);
        std::fill(m_shared.begin(), m_shared.end(), static_cast<std::uint8_t>(0));
        for (std::size_t g = 0; g < groups.size(); ++g)
        {
            for (const std::size_t member : groups[g])
            {
                for (const std::uint32_t vertex : clusters[member].vertices)
                {
                    const std::uint32_t position = m_positionOf[vertex];
                    if (m_groupOf[position] == kNone)
                    {
                        m_groupOf[position] = static_cast<std::uint32_t>(g);
                    }
                    else if (m_groupOf[position] != g)
                    {
                        m_shared[position] = 1;
                    }
                }
            }
        }
    }

    // Simplifies the triangles of a group with its border locked. Empty if the group is stuck.
    std::vector<std::uint32_t> Simplify(const std::vector<std::uint32_t>& indices, float& error)
    {
        m_local.Load(indices, m_positions);
        const std::vector<std::uint32_t>& vertices = m_local.GetVertices();
        std::vector<unsigned char> locked(vertices.size(), 0);
        for (std::size_t i = 0; i < vertices.size(); ++i)
        {
            const std::uint32_t position = m_positionOf[vertices[i]];
            if (m_shared[position] != 0 || m_frozen[position] != 0)
            {
                locked[i] = meshopt_SimplifyVertex_Lock;
            }
        }
        const std::size_t triangles = indices.size() / 3;
        const auto target = static_cast<std::size_t>(static_cast<float>(triangles) * m_settings.simplifyRatio);
        std::vector<std::uint32_t> result(indices.size());
        result.resize(meshopt_simplifyWithAttributes(
            result.data(), m_local.GetIndices().data(), indices.size(), m_local.GetPositions().data(), vertices.size(),
            3 * sizeof(float), nullptr, 0, nullptr, 0, locked.data(), std::max<std::size_t>(target, 1) * 3,
            std::numeric_limits<float>::max(), meshopt_SimplifyErrorAbsolute, &error));
        if (static_cast<float>(result.size() / 3) > static_cast<float>(triangles) * m_settings.stuckRatio)
        {
            result.clear();
        }
        for (std::uint32_t& index : result)
        {
            index = vertices[index];
        }
        return result;
    }

    void AddGroup(const std::vector<PendingCluster>& clusters, const std::vector<std::size_t>& members,
                  bool simplify, std::uint16_t level, std::vector<PendingCluster>& next)
    {
        std::vector<Sphere> spheres;
        float childError = 0.0f;
        for (const std::size_t member : members)
        {
            const core::MeshCluster& cluster = clusters[member].cluster;
            Sphere& sphere = spheres.emplace_back();
            std::copy_n(cluster.m_lodCenter, 3, sphere.center);
            sphere.radius = cluster.m_lodRadius;
            childError = std::max(childError, cluster.m_lodError);
        }
        const Sphere sphere = SphereBounds::Enclose(spheres);

        core::MeshClusterGroup group;
        std::copy_n(sphere.center, 3, group.m_center);
        group.m_radius = sphere.radius;
        group.m_firstCluster = static_cast<std::uint32_t>(m_mesh.clusters.size());
        group.m_clusterCount = static_cast<std::uint32_t>(members.size());

        std::vector<std::uint32_t> simplified;
        float error = 0.0f;
        if (simplify)
        {
            simplified = Simplify(Triangles(clusters, members), error);
        }
        // The distance to LOD 0 is at most that of the clusters plus that of this step.
        const float parentError = childError + error;
        if (!simplified.empty() && parentError < kRootError)
        {
            group.m_parentError = parentError;
            const std::size_t first = next.size();
            m_splitter.Split(simplified, next);
            for (std::size_t i = first; i < next.size(); ++i)
            {
                core::MeshCluster& cluster = next[i].cluster;
                std::copy_n(group.m_center, 3, cluster.m_lodCenter);
                cluster.m_lodRadius = group.m_radius;
                cluster.m_lodError = group.m_parentError;
                cluster.m_level = static_cast<std::uint16_t>(level + 1);
                cluster.m_submesh = clusters[members.front()].cluster.m_submesh;
            }
        }
        else
        {
            // These clusters stay: their neighbors must keep matching them at every coarser level.
            for (const std::size_t member : members)
            {
                for (const std::uint32_t vertex : clusters[member].vertices)
                {
                    m_frozen[m_positionOf[vertex]] = 1;
                }
            }
        }

        for (const std::size_t member : members)
        {
            const PendingCluster& pending = clusters[member];
            core::MeshCluster cluster = pending.cluster;
            cluster.m_firstVertex = static_cast<std::uint32_t>(m_mesh.vertices.size());
            cluster.m_firstTriangle = static_cast<std::uint32_t>(m_mesh.triangles.size() / 3);
            cluster.m_group = static_cast<std::uint32_t>(m_mesh.groups.size());
            m_mesh.clusters.push_back(cluster);
            m_mesh.vertices.insert(m_mesh.vertices.end(), pending.vertices.begin(), pending.vertices.end());
            m_mesh.triangles.insert(m_mesh.triangles.end(), pending.triangles.begin(), pending.triangles.end());
        }
        m_mesh.groups.push_back(group);
    }

    const LodData& m_lod0;
    const ClusterSettings& m_settings;
    std::vector<float> m_positions;
    std::vector<std::uint32_t> m_positionOf;
    std::vector<std::uint8_t> m_frozen; // By position: never moves again.
    std::vector<std::uint32_t> m_groupOf; // By position, at the current level.
    std::vector<std::uint8_t> m_shared; // By position, at the current level.
    ClusterSplitter m_splitter;
    LocalMesh m_local;
    ClusterMesh m_mesh;
};

// Positions too large for float arithmetic give values that readers reject.
bool AreFinite(const ClusterMesh& mesh) noexcept
{
    const auto isFinite = [](const float (&center)[3], float radius) {
        return std::isfinite(center[0]) && std::isfinite(center[1]) && std::isfinite(center[2]) &&
               std::isfinite(radius);
    };
    return std::all_of(mesh.clusters.begin(), mesh.clusters.end(), [&](const core::MeshCluster& cluster) {
        return isFinite(cluster.m_boundsCenter, cluster.m_boundsRadius) &&
               isFinite(cluster.m_lodCenter, cluster.m_lodRadius);
    }) && std::all_of(mesh.groups.begin(), mesh.groups.end(), [&](const core::MeshClusterGroup& group) {
        return isFinite(group.m_center, group.m_radius);
    });
}

} // namespace

ClusterMesh ClusterBuilder::Build(const LodData& lod0, const ClusterSettings& settings)
{
    std::size_t triangles = 0;
    for (const SubmeshData& submesh : lod0.submeshes)
    {
        triangles += submesh.indices.size() / 3;
    }
    if (!settings.isEnabled || triangles == 0 || triangles < settings.minTriangles)
    {
        return {};
    }
    ClusterMesh mesh = HierarchicalSimplification(lod0, settings).Run();
    if (!AreFinite(mesh) || !ClusterHierarchy::Build(mesh))
    {
        return {};
    }
    return mesh;
}

} // namespace reality::cooker
