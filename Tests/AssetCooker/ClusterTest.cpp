#include "ClusterFile.h"
#include "CookFixture.h"
#include "MeshChecks.h"
#include "TestModels.h"

#include <RealityCore/Formats/MeshClusterFormat.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace meshtest;

namespace
{

constexpr float kRootError = MeshClusterFormat::kRootError;

struct Hierarchy
{
    std::vector<MeshCluster> clusters;
    std::vector<MeshClusterGroup> groups;
    std::vector<MeshClusterNode> nodes;
    std::vector<std::uint32_t> vertices;
    std::vector<std::uint32_t> triangles;
    std::vector<MeshVertexPosition> positions; // Of LOD 0.
    std::vector<std::uint32_t> lodIndices; // Of LOD 0.
    std::vector<std::uint32_t> welded; // Of each vertex of LOD 0: the number of its position.
    std::uint32_t submeshCount = 0;
};

Hierarchy Read(const std::vector<std::byte>& bytes)
{
    REQUIRE(ClusterFile::Open(bytes) == AssetReadResult::Success);
    const ClusterFile file(bytes);
    Hierarchy h;
    h.clusters = file.Read<MeshCluster>(MeshSection::Clusters);
    h.groups = file.Read<MeshClusterGroup>(MeshSection::ClusterGroups);
    h.nodes = file.Read<MeshClusterNode>(MeshSection::ClusterNodes);
    h.vertices = file.Read<std::uint32_t>(MeshSection::ClusterVertices);
    h.triangles = file.Read<std::uint32_t>(MeshSection::ClusterTriangles);
    h.positions = file.Read<MeshVertexPosition>(MeshSection::Positions);
    h.submeshCount = file.Read<MeshLod>(MeshSection::Lods).at(0).m_submeshCount;
    h.lodIndices = Indices(Open(bytes), 0);
    std::map<std::array<float, 3>, std::uint32_t> ids;
    for (const MeshVertexPosition& p : h.positions)
    {
        const std::array<float, 3> key{p.m_position[0], p.m_position[1], p.m_position[2]};
        h.welded.push_back(ids.emplace(key, static_cast<std::uint32_t>(ids.size())).first->second);
    }
    return h;
}

std::vector<std::byte> CookOne(const std::vector<std::byte>& model, const reality::cooker::CookSettings& settings = {})
{
    CookFixture fixture;
    fixture.Write("Model.glb", model);
    const bool cooked = fixture.Cook(settings);
    INFO(fixture.GetErrors());
    REQUIRE(cooked);
    CHECK(fixture.GetWarnings() == "");
    return fixture.ReadOutput().at("Model.rmesh");
}

// The vertices of LOD 0 of a triangle of a cluster.
std::array<std::uint32_t, 3> Corners(const Hierarchy& h, const MeshCluster& cluster, std::uint32_t triangle)
{
    const std::uint32_t packed = h.triangles[cluster.m_firstTriangle + triangle];
    return {h.vertices[cluster.m_firstVertex + (packed & 0xFF)],
            h.vertices[cluster.m_firstVertex + ((packed >> 8) & 0xFF)],
            h.vertices[cluster.m_firstVertex + ((packed >> 16) & 0xFF)]};
}

// The boundary of a set of triangles, by position: for each edge, how many times it is walked in one direction minus how
// many in the other. Empty for a closed surface, however non-manifold. Sorted by edge, without zeros.
using Boundary = std::vector<std::pair<std::uint64_t, int>>;

void Simplify(Boundary& boundary)
{
    std::sort(boundary.begin(), boundary.end());
    std::size_t kept = 0;
    for (std::size_t i = 0; i < boundary.size();)
    {
        const std::uint64_t edge = boundary[i].first;
        int count = 0;
        for (; i < boundary.size() && boundary[i].first == edge; ++i)
        {
            count += boundary[i].second;
        }
        if (count != 0)
        {
            boundary[kept++] = {edge, count};
        }
    }
    boundary.resize(kept);
}

struct Surface
{
    Boundary boundary;
    double volume = 0.0; // Signed: a part drawn twice or missing changes it.
    double area = 0.0;
    std::size_t triangles = 0;

    void Add(const Hierarchy& h, const std::array<std::uint32_t, 3>& corners)
    {
        for (int i = 0; i < 3; ++i)
        {
            const std::uint64_t a = h.welded[corners[i]];
            const std::uint64_t b = h.welded[corners[(i + 1) % 3]];
            if (a != b)
            {
                boundary.emplace_back(std::min(a, b) << 32 | std::max(a, b), a < b ? 1 : -1);
            }
        }
        const float* p = h.positions[corners[0]].m_position;
        const float* q = h.positions[corners[1]].m_position;
        const float* r = h.positions[corners[2]].m_position;
        volume += (double{p[0]} * (double{q[1]} * r[2] - double{q[2]} * r[1]) +
                   double{p[1]} * (double{q[2]} * r[0] - double{q[0]} * r[2]) +
                   double{p[2]} * (double{q[0]} * r[1] - double{q[1]} * r[0])) /
                  6.0;
        double u[3];
        double v[3];
        for (int axis = 0; axis < 3; ++axis)
        {
            u[axis] = double{q[axis]} - p[axis];
            v[axis] = double{r[axis]} - p[axis];
        }
        const double cross[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
        area += std::sqrt(cross[0] * cross[0] + cross[1] * cross[1] + cross[2] * cross[2]) / 2.0;
        ++triangles;
    }
};

Surface Original(const Hierarchy& h)
{
    Surface surface;
    for (std::size_t i = 0; i + 2 < h.lodIndices.size(); i += 3)
    {
        surface.Add(h, {h.lodIndices[i], h.lodIndices[i + 1], h.lodIndices[i + 2]});
    }
    Simplify(surface.boundary);
    return surface;
}

// Each cluster on its own, so that each of the many cuts only adds up the borders.
std::vector<Surface> PerCluster(const Hierarchy& h)
{
    std::vector<Surface> surfaces(h.clusters.size());
    for (std::size_t c = 0; c < h.clusters.size(); ++c)
    {
        for (std::uint32_t t = 0; t < h.clusters[c].m_triangleCount; ++t)
        {
            surfaces[c].Add(h, Corners(h, h.clusters[c], t));
        }
        Simplify(surfaces[c].boundary);
    }
    return surfaces;
}

Surface Draw(const std::vector<Surface>& clusters, const std::vector<bool>& drawn)
{
    Surface surface;
    for (std::size_t c = 0; c < clusters.size(); ++c)
    {
        if (drawn[c])
        {
            const Surface& cluster = clusters[c];
            surface.boundary.insert(surface.boundary.end(), cluster.boundary.begin(), cluster.boundary.end());
            surface.volume += cluster.volume;
            surface.area += cluster.area;
            surface.triangles += cluster.triangles;
        }
    }
    Simplify(surface.boundary);
    return surface;
}

// The bits that a cluster copies from the group that it replaces.
using LodKey = std::array<std::uint32_t, 5>;

LodKey Key(const float (&center)[3], float radius, float error)
{
    LodKey key{};
    std::memcpy(key.data(), center, sizeof(center));
    std::memcpy(&key[3], &radius, sizeof(radius));
    std::memcpy(&key[4], &error, sizeof(error));
    return key;
}

// The rules of spheres and errors with which any cut is a whole surface, and those of the tree.
void CheckStructure(const Hierarchy& h)
{
    REQUIRE(!h.clusters.empty());
    std::multimap<LodKey, std::size_t> producers;
    for (std::size_t g = 0; g < h.groups.size(); ++g)
    {
        producers.emplace(Key(h.groups[g].m_center, h.groups[g].m_radius, h.groups[g].m_parentError), g);
    }
    const auto contains = [](const float (&center)[3], float radius, const float* point, float pointRadius) {
        double squared = 0.0;
        for (int axis = 0; axis < 3; ++axis)
        {
            squared += (double{point[axis]} - center[axis]) * (double{point[axis]} - center[axis]);
        }
        return std::sqrt(squared) + pointRadius <= double{radius};
    };

    for (const MeshCluster& cluster : h.clusters)
    {
        CHECK(cluster.m_vertexCount >= 3);
        CHECK(cluster.m_vertexCount <= MeshClusterFormat::kMaxVertices);
        CHECK(cluster.m_triangleCount >= 1);
        CHECK(cluster.m_triangleCount <= MeshClusterFormat::kMaxTriangles);
        CHECK(cluster.m_submesh < h.submeshCount);
        const MeshClusterGroup& group = h.groups[cluster.m_group];
        REQUIRE(cluster.m_lodError <= group.m_parentError);
        REQUIRE(contains(group.m_center, group.m_radius, cluster.m_lodCenter, cluster.m_lodRadius));
        for (std::uint32_t v = 0; v < cluster.m_vertexCount; ++v)
        {
            const float* p = h.positions[h.vertices[cluster.m_firstVertex + v]].m_position;
            REQUIRE(contains(cluster.m_boundsCenter, cluster.m_boundsRadius, p, 0.0f));
            REQUIRE(contains(group.m_center, group.m_radius, p, 0.0f));
        }
        if (cluster.m_level == 0)
        {
            CHECK(cluster.m_lodError == 0.0f);
            CHECK(Key(cluster.m_lodCenter, cluster.m_lodRadius, 0.0f) ==
                  Key(cluster.m_boundsCenter, cluster.m_boundsRadius, 0.0f));
        }
        else
        {
            // Bit by bit those of a group of the previous level and the same submesh.
            const auto [first, last] =
                producers.equal_range(Key(cluster.m_lodCenter, cluster.m_lodRadius, cluster.m_lodError));
            REQUIRE(first != last);
            const MeshCluster& source = h.clusters[h.groups[first->second].m_firstCluster];
            CHECK(source.m_level + 1 == cluster.m_level);
            CHECK(source.m_submesh == cluster.m_submesh);
        }
    }
    for (const MeshClusterGroup& group : h.groups)
    {
        CHECK(group.m_clusterCount <= MeshClusterFormat::kMaxGroupClusters);
        for (std::uint32_t c = 0; c < group.m_clusterCount; ++c)
        {
            CHECK(h.clusters[group.m_firstCluster + c].m_level == h.clusters[group.m_firstCluster].m_level);
            CHECK(h.clusters[group.m_firstCluster + c].m_submesh == h.clusters[group.m_firstCluster].m_submesh);
        }
    }
    for (const MeshClusterNode& node : h.nodes)
    {
        CHECK(node.m_childCount <= MeshClusterFormat::kMaxNodeChildren);
        for (std::uint32_t i = node.m_firstChild; i < node.m_firstChild + node.m_childCount; ++i)
        {
            const float* center = node.m_isLeaf != 0 ? h.groups[i].m_center : h.nodes[i].m_center;
            const float radius = node.m_isLeaf != 0 ? h.groups[i].m_radius : h.nodes[i].m_radius;
            const float error = node.m_isLeaf != 0 ? h.groups[i].m_parentError : h.nodes[i].m_maxParentError;
            CHECK(contains(node.m_center, node.m_radius, center, radius));
            CHECK(error <= node.m_maxParentError);
        }
    }
}

// What MeshCluster promises: a cluster that its cone rejects has only triangles that are seen from behind.
std::size_t CheckCones(const Hierarchy& h)
{
    std::size_t rejected = 0;
    for (const std::array<double, 3>& camera : {std::array<double, 3>{0, 0, 0}, std::array<double, 3>{5, 0, 0},
                                                std::array<double, 3>{-2, 3, 1}, std::array<double, 3>{0, -1.5, -4}})
    {
        for (const MeshCluster& cluster : h.clusters)
        {
            double toCenter[3];
            for (int i = 0; i < 3; ++i)
            {
                toCenter[i] = double{cluster.m_boundsCenter[i]} - camera[i];
            }
            const double distance =
                std::sqrt(toCenter[0] * toCenter[0] + toCenter[1] * toCenter[1] + toCenter[2] * toCenter[2]);
            const double along = (toCenter[0] * cluster.m_coneAxis[0] + toCenter[1] * cluster.m_coneAxis[1] +
                                  toCenter[2] * cluster.m_coneAxis[2]) / 127.0;
            if (cluster.m_coneCutoff == 127 ||
                along < cluster.m_coneCutoff / 127.0 * distance + cluster.m_boundsRadius)
            {
                continue;
            }
            ++rejected;
            for (std::uint32_t t = 0; t < cluster.m_triangleCount; ++t)
            {
                const auto corners = Corners(h, cluster, t);
                const float* p = h.positions[corners[0]].m_position;
                const float* q = h.positions[corners[1]].m_position;
                const float* r = h.positions[corners[2]].m_position;
                double u[3];
                double v[3];
                double view[3];
                for (int i = 0; i < 3; ++i)
                {
                    u[i] = double{q[i]} - p[i];
                    v[i] = double{r[i]} - p[i];
                    view[i] = double{p[i]} - camera[i];
                }
                const double facing = (u[1] * v[2] - u[2] * v[1]) * view[0] + (u[2] * v[0] - u[0] * v[2]) * view[1] +
                                      (u[0] * v[1] - u[1] * v[0]) * view[2];
                REQUIRE(facing >= -1e-9); // Counterclockwise is the front.
            }
        }
    }
    return rejected;
}

// The projected error of rmesh.md.
bool IsAcceptable(const float (&center)[3], float radius, float error, const std::array<float, 3>& camera,
                  float threshold)
{
    float squared = 0.0f;
    for (int axis = 0; axis < 3; ++axis)
    {
        squared += (center[axis] - camera[axis]) * (center[axis] - camera[axis]);
    }
    constexpr float kNear = 0.01f;
    return error != kRootError && error <= threshold * std::max(std::sqrt(squared) - radius, kNear);
}

std::vector<bool> CameraCut(const Hierarchy& h, const std::array<float, 3>& camera, float threshold)
{
    std::vector<bool> drawn;
    for (const MeshCluster& cluster : h.clusters)
    {
        const MeshClusterGroup& group = h.groups[cluster.m_group];
        drawn.push_back(
            IsAcceptable(cluster.m_lodCenter, cluster.m_lodRadius, cluster.m_lodError, camera, threshold) &&
            !IsAcceptable(group.m_center, group.m_radius, group.m_parentError, camera, threshold));
    }
    return drawn;
}

// The same through the nodes, as a renderer does.
std::vector<bool> TreeCut(const Hierarchy& h, const std::array<float, 3>& camera, float threshold)
{
    const std::vector<bool> flat = CameraCut(h, camera, threshold);
    std::vector<bool> drawn(h.clusters.size(), false);
    std::vector<std::uint32_t> pending{0};
    while (!pending.empty())
    {
        const MeshClusterNode& node = h.nodes[pending.back()];
        pending.pop_back();
        if (IsAcceptable(node.m_center, node.m_radius, node.m_maxParentError, camera, threshold))
        {
            continue;
        }
        for (std::uint32_t i = node.m_firstChild; i < node.m_firstChild + node.m_childCount; ++i)
        {
            if (node.m_isLeaf == 0)
            {
                pending.push_back(i);
                continue;
            }
            const MeshClusterGroup& group = h.groups[i];
            for (std::uint32_t c = group.m_firstCluster; c < group.m_firstCluster + group.m_clusterCount; ++c)
            {
                drawn[c] = flat[c];
            }
        }
    }
    return drawn;
}

// Any cut of the hierarchy, not only those that a camera gives: a random set of groups replaced by their clusters of the
// next level, where a group is replaced only if those that made its clusters are.
std::vector<bool> RandomCut(const Hierarchy& h, std::uint32_t seed, std::uint32_t percent)
{
    std::uint32_t random = seed;
    const auto next = [&random] {
        random = random * 1664525u + 1013904223u;
        return random >> 8;
    };
    std::vector<std::size_t> order(h.groups.size());
    for (std::size_t g = 0; g < order.size(); ++g)
    {
        order[g] = g;
    }
    std::stable_sort(order.begin(), order.end(), [&h](std::size_t a, std::size_t b) {
        return h.clusters[h.groups[a].m_firstCluster].m_level < h.clusters[h.groups[b].m_firstCluster].m_level;
    });
    // By the bits that the clusters of the next level copy.
    std::map<LodKey, bool> replaced;
    const auto isReplaced = [&replaced](const MeshCluster& cluster) {
        const auto found = replaced.find(Key(cluster.m_lodCenter, cluster.m_lodRadius, cluster.m_lodError));
        return cluster.m_level == 0 || (found != replaced.end() && found->second);
    };
    for (const std::size_t g : order)
    {
        const MeshClusterGroup& group = h.groups[g];
        bool possible = group.m_parentError != kRootError && next() % 100 < percent;
        for (std::uint32_t c = 0; c < group.m_clusterCount; ++c)
        {
            possible = possible && isReplaced(h.clusters[group.m_firstCluster + c]);
        }
        replaced[Key(group.m_center, group.m_radius, group.m_parentError)] = possible;
    }
    std::vector<bool> drawn;
    for (const MeshCluster& cluster : h.clusters)
    {
        const MeshClusterGroup& group = h.groups[cluster.m_group];
        drawn.push_back(isReplaced(cluster) && !replaced[Key(group.m_center, group.m_radius, group.m_parentError)]);
    }
    return drawn;
}

// Every cut must have the same border as the original, up to the simplification of the open borders of the mesh.
void CheckCut(const Hierarchy& h, const std::vector<Surface>& clusters, const Surface& original,
              const std::set<std::uint64_t>& openBorder, const std::vector<bool>& drawn)
{
    const Surface surface = Draw(clusters, drawn);
    REQUIRE(surface.triangles > 0);
    if (openBorder.empty())
    {
        REQUIRE(surface.boundary.size() == 0);
        // A surface at a distance of at most the error changes the volume by about its area times the error: a part
        // drawn twice or left out would change it by much more in the fine cuts.
        float error = 0.0f;
        for (std::size_t c = 0; c < drawn.size(); ++c)
        {
            error = drawn[c] ? std::max(error, h.clusters[c].m_lodError) : error;
        }
        CHECK(std::abs(surface.volume - original.volume) <=
              original.area * double{error} + std::abs(original.volume) * 0.005);
        return;
    }
    for (const auto& [edge, count] : surface.boundary)
    {
        REQUIRE(std::abs(count) == 1);
        REQUIRE(openBorder.contains(edge >> 32));
        REQUIRE(openBorder.contains(edge & 0xFFFFFFFF));
    }
}

void CheckEveryCut(const Hierarchy& h)
{
    CheckStructure(h);
    CheckCones(h);
    const Surface original = Original(h);
    std::set<std::uint64_t> openBorder;
    for (const auto& [edge, count] : original.boundary)
    {
        openBorder.insert({edge >> 32, edge & 0xFFFFFFFF});
    }
    const std::vector<Surface> clusters = PerCluster(h);

    // Level 0 is the original geometry.
    std::vector<bool> level0;
    for (const MeshCluster& cluster : h.clusters)
    {
        level0.push_back(cluster.m_level == 0);
    }
    const Surface finest = Draw(clusters, level0);
    CHECK(finest.triangles == original.triangles);
    CHECK(finest.boundary == original.boundary);

    // Every error threshold of the mesh, as if the camera saw all of it from the same distance.
    std::set<float> errors{0.0f};
    for (const MeshClusterGroup& group : h.groups)
    {
        if (group.m_parentError != kRootError)
        {
            errors.insert(group.m_parentError);
        }
    }
    std::size_t coarsest = original.triangles;
    for (const float threshold : errors)
    {
        std::vector<bool> drawn;
        for (const MeshCluster& cluster : h.clusters)
        {
            drawn.push_back(cluster.m_lodError <= threshold && h.groups[cluster.m_group].m_parentError > threshold);
        }
        CAPTURE(threshold);
        CheckCut(h, clusters, original, openBorder, drawn);
        coarsest = std::min(coarsest, Draw(clusters, drawn).triangles);
    }
    CHECK(coarsest < original.triangles / 4);

    // Cameras around, near and inside the mesh: different levels in different places.
    bool mixed = false;
    for (const std::array<float, 3>& camera : {std::array<float, 3>{0, 0, 0}, std::array<float, 3>{1.05f, 0.1f, 0.2f},
                                               std::array<float, 3>{-3, 1, 2}, std::array<float, 3>{0, 12, 0},
                                               std::array<float, 3>{4, 2, 7}})
    {
        for (const float threshold : {0.0f, 0.0005f, 0.002f, 0.008f, 0.03f, 0.1f, 1.0f})
        {
            CAPTURE(camera[0]);
            CAPTURE(threshold);
            const std::vector<bool> drawn = CameraCut(h, camera, threshold);
            CheckCut(h, clusters, original, openBorder, drawn);
            CHECK(TreeCut(h, camera, threshold) == drawn);
            std::set<std::uint16_t> levels;
            for (std::size_t c = 0; c < drawn.size(); ++c)
            {
                if (drawn[c])
                {
                    levels.insert(h.clusters[c].m_level);
                }
            }
            mixed = mixed || levels.size() > 1;
        }
    }
    CHECK(mixed);

    for (std::uint32_t seed = 0; seed < 100; ++seed)
    {
        CAPTURE(seed);
        CheckCut(h, clusters, original, openBorder, RandomCut(h, seed, 20 + seed % 81));
    }
}

} // namespace

TEST_CASE("No cut of a closed mesh with UV seams and two materials has cracks")
{
    const Hierarchy h = Read(CookOne(TestModels::Sphere()));
    CHECK(h.submeshCount == 2);
    CHECK(Original(h).boundary.empty());
    CHECK(CheckCones(h) > 0); // The test of the cones is not empty.
    CheckEveryCut(h);
}

TEST_CASE("No cut of a mesh with hard edges has cracks")
{
    const Hierarchy h = Read(CookOne(TestModels::Cube()));
    CHECK(Original(h).boundary.empty());
    CheckEveryCut(h);
}

TEST_CASE("No cut of an open mesh has cracks")
{
    const Hierarchy h = Read(CookOne(TestModels::Grid()));
    CHECK_FALSE(Original(h).boundary.empty());
    CheckEveryCut(h);
}

TEST_CASE("The sizes of the groups and the ratios keep the limits of the format")
{
    for (const std::uint32_t groupSize : {4u, 24u})
    {
        CAPTURE(groupSize);
        reality::cooker::CookSettings settings;
        settings.clusters.groupSize = groupSize;
        settings.clusters.simplifyRatio = groupSize == 4 ? 0.25f : 0.75f;
        settings.clusters.stuckRatio = 0.95f;
        settings.clusters.coneWeight = groupSize == 4 ? 0.0f : 1.0f;
        CheckEveryCut(Read(CookOne(TestModels::Sphere(48), settings)));
    }
}

TEST_CASE("Triangles that cannot be simplified are roots that are always drawn")
{
    reality::cooker::CookSettings settings;
    settings.clusters.simplifyRatio = 0.5f;
    settings.clusters.stuckRatio = 0.01f; // Every group is stuck.
    const Hierarchy h = Read(CookOne(TestModels::Sphere(), settings));
    CheckStructure(h);
    for (const MeshClusterGroup& group : h.groups)
    {
        CHECK(group.m_parentError == kRootError);
    }
    const Surface original = Original(h);
    const Surface drawn = Draw(PerCluster(h), CameraCut(h, {0, 100, 0}, 10.0f));
    CHECK(drawn.triangles == original.triangles);
    CHECK(drawn.boundary.empty());
}

TEST_CASE("Small meshes and disabled hierarchies have no cluster sections")
{
    reality::cooker::CookSettings disabled;
    disabled.clusters.isEnabled = false;
    reality::cooker::CookSettings larger;
    larger.clusters.minTriangles = 1'000'000;
    for (const auto& settings : {disabled, larger, reality::cooker::CookSettings{}})
    {
        const bool isSmall = settings.clusters.isEnabled && settings.clusters.minTriangles == 1024;
        const std::vector<std::byte> bytes =
            CookOne(isSmall ? TestModels::Sphere(4) : TestModels::Sphere(), settings);
        CHECK(ClusterFile::Open(bytes) == AssetReadResult::Success);
        const AssetFile file = Open(bytes);
        for (std::uint32_t type = 48; type <= 52; ++type)
        {
            CHECK_FALSE(file.Has(type));
        }
    }
}

TEST_CASE("Cooking a hierarchy of clusters twice gives the same bytes, in optional sections")
{
    const std::vector<std::byte> bytes = CookOne(TestModels::Sphere());
    CHECK(CookOne(TestModels::Sphere()) == bytes);
    const AssetFile file = Open(bytes);
    for (std::uint32_t type = 48; type <= 52; ++type)
    {
        REQUIRE(file.Has(type));
        CHECK(file.GetFlags(type) == 0);
    }
}
