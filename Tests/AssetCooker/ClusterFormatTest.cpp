#include "ClusterFile.h"
#include "CookFixture.h"
#include "TestModels.h"

#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Formats/MeshClusterFormat.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>

using namespace reality::core;

namespace
{

constexpr auto kCorrupt = AssetReadResult::Corrupt;
constexpr auto kSuccess = AssetReadResult::Success;
constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
constexpr float kInfinity = std::numeric_limits<float>::infinity();

const std::vector<std::byte>& Cooked()
{
    static const std::vector<std::byte> bytes = [] {
        CookFixture fixture;
        fixture.Write("Model.glb", TestModels::Sphere());
        REQUIRE(fixture.Cook());
        return fixture.ReadOutput().at("Model.rmesh");
    }();
    return bytes;
}

// The result after changing one element of one section.
template <class T, class Change>
AssetReadResult With(MeshSection section, std::size_t element, Change change)
{
    ClusterFile file(Cooked());
    std::vector<T> elements = file.Read<T>(section);
    REQUIRE(element < elements.size());
    change(elements[element]);
    file.Replace(section, elements);
    return ClusterFile::Open(file.Build());
}

template <class Change>
AssetReadResult Cluster(Change change)
{
    return With<MeshCluster>(MeshSection::Clusters, 1, change);
}

template <class Change>
AssetReadResult Group(Change change)
{
    return With<MeshClusterGroup>(MeshSection::ClusterGroups, 1, change);
}

template <class Change>
AssetReadResult Node(std::size_t node, Change change)
{
    return With<MeshClusterNode>(MeshSection::ClusterNodes, node, change);
}

// A hierarchy of one triangle under a chain of nodes of this depth.
AssetReadResult Chain(std::uint32_t depth)
{
    ClusterFile file(Cooked());
    MeshCluster cluster;
    cluster.m_vertexCount = 3;
    cluster.m_triangleCount = 1;
    MeshClusterGroup group;
    group.m_clusterCount = 1;
    std::vector<MeshClusterNode> nodes(depth);
    for (std::uint32_t i = 0; i < depth; ++i)
    {
        nodes[i].m_childCount = 1;
        nodes[i].m_firstChild = i + 1 < depth ? i + 1 : 0;
        nodes[i].m_isLeaf = i + 1 < depth ? 0 : 1;
    }
    file.Replace(MeshSection::Clusters, std::vector{cluster});
    file.Replace(MeshSection::ClusterGroups, std::vector{group});
    file.Replace(MeshSection::ClusterNodes, nodes);
    file.Replace(MeshSection::ClusterVertices, std::vector<std::uint32_t>{0, 1, 2});
    file.Replace(MeshSection::ClusterTriangles, std::vector<std::uint32_t>{0x020100});
    return ClusterFile::Open(file.Build());
}

} // namespace

TEST_CASE("MeshView: gives the hierarchy of clusters of a cooked mesh")
{
    AssetBuffer buffer = AssetBuffer::Allocate(Cooked().size());
    std::memcpy(buffer.GetBytes().data(), Cooked().data(), Cooked().size());
    MeshView view;
    REQUIRE(MeshView::Open(buffer.GetBytes(), view) == kSuccess);
    const MeshClusterStreams& clusters = view.GetClusters();
    CHECK_FALSE(clusters.IsEmpty());
    CHECK(clusters.m_nodeDepth >= 2);
    CHECK(clusters.m_nodeDepth <= MeshClusterFormat::kMaxNodeDepth);
    CHECK(clusters.m_groups.size() > 1);
    CHECK(ClusterFile::Open(ClusterFile(Cooked()).Build()) == kSuccess); // The rewrite of the tests is faithful.
}

TEST_CASE("MeshView: the cluster sections are all or none")
{
    constexpr MeshSection kSections[] = {MeshSection::Clusters, MeshSection::ClusterGroups, MeshSection::ClusterNodes,
                                         MeshSection::ClusterVertices, MeshSection::ClusterTriangles};
    ClusterFile none(Cooked());
    for (const MeshSection section : kSections)
    {
        CAPTURE(static_cast<std::uint32_t>(section));
        ClusterFile one(Cooked());
        one.Remove(section);
        CHECK(ClusterFile::Open(one.Build()) == kCorrupt);
        none.Remove(section);
    }
    CHECK(ClusterFile::Open(none.Build()) == kSuccess);
}

TEST_CASE("MeshView: damaged clusters")
{
    CHECK(Cluster([](MeshCluster& c) { c.m_vertexCount = 2; }) == kCorrupt);
    CHECK(Cluster([](MeshCluster& c) { c.m_vertexCount = 65; }) == kCorrupt);
    CHECK(Cluster([](MeshCluster& c) { c.m_triangleCount = 0; }) == kCorrupt);
    CHECK(Cluster([](MeshCluster& c) { c.m_triangleCount = 125; }) == kCorrupt);
    CHECK(Cluster([](MeshCluster& c) { ++c.m_firstVertex; }) == kCorrupt);
    CHECK(Cluster([](MeshCluster& c) { c.m_firstVertex = 0xFFFFFFFF; }) == kCorrupt);
    CHECK(Cluster([](MeshCluster& c) { ++c.m_firstTriangle; }) == kCorrupt);
    CHECK(Cluster([](MeshCluster& c) { c.m_submesh = 2; }) == kCorrupt);
    CHECK(Cluster([](MeshCluster& c) { ++c.m_group; }) == kCorrupt);
    CHECK(Cluster([](MeshCluster& c) { c.m_reserved = 1; }) == kCorrupt);
    CHECK(Cluster([](MeshCluster& c) { c.m_boundsCenter[1] = kNaN; }) == kCorrupt);
    CHECK(Cluster([](MeshCluster& c) { c.m_boundsRadius = -1.0f; }) == kCorrupt);
    CHECK(Cluster([](MeshCluster& c) { c.m_lodCenter[2] = kInfinity; }) == kCorrupt);
    CHECK(Cluster([](MeshCluster& c) { c.m_lodRadius = kNaN; }) == kCorrupt);
    CHECK(Cluster([](MeshCluster& c) { c.m_lodError = -0.5f; }) == kCorrupt);

    const auto vertex = [](std::uint32_t& value) { value = 0x7FFFFFFF; };
    CHECK(With<std::uint32_t>(MeshSection::ClusterVertices, 5, vertex) == kCorrupt);
    for (const std::uint32_t triangle : {0x000040u, 0x004000u, 0x400000u, 0x01000000u})
    {
        CAPTURE(triangle);
        const auto change = [triangle](std::uint32_t& value) { value = triangle; };
        CHECK(With<std::uint32_t>(MeshSection::ClusterTriangles, 3, change) == kCorrupt);
    }
}

TEST_CASE("MeshView: damaged groups and nodes")
{
    CHECK(Group([](MeshClusterGroup& g) { g.m_clusterCount = 0; }) == kCorrupt);
    CHECK(Group([](MeshClusterGroup& g) { g.m_clusterCount = 33; }) == kCorrupt);
    CHECK(Group([](MeshClusterGroup& g) { --g.m_clusterCount; }) == kCorrupt);
    CHECK(Group([](MeshClusterGroup& g) { ++g.m_firstCluster; }) == kCorrupt);
    CHECK(Group([](MeshClusterGroup& g) { g.m_reserved = 1; }) == kCorrupt);
    CHECK(Group([](MeshClusterGroup& g) { g.m_center[0] = kNaN; }) == kCorrupt);
    CHECK(Group([](MeshClusterGroup& g) { g.m_parentError = kInfinity; }) == kCorrupt);

    CHECK(Node(0, [](MeshClusterNode& n) { n.m_childCount = 0; }) == kCorrupt);
    CHECK(Node(0, [](MeshClusterNode& n) { n.m_childCount = 9; }) == kCorrupt);
    CHECK(Node(0, [](MeshClusterNode& n) { n.m_firstChild = 0; }) == kCorrupt); // A cycle.
    CHECK(Node(0, [](MeshClusterNode& n) { n.m_firstChild = 0xFFFFFFFF; }) == kCorrupt);
    CHECK(Node(0, [](MeshClusterNode& n) { n.m_isLeaf = 2; }) == kCorrupt);
    CHECK(Node(0, [](MeshClusterNode& n) { n.m_isLeaf = 1; }) == kCorrupt);
    CHECK(Node(1, [](MeshClusterNode& n) { ++n.m_firstChild; }) == kCorrupt);
    CHECK(Node(1, [](MeshClusterNode& n) { n.m_radius = kNaN; }) == kCorrupt);
    CHECK(Node(1, [](MeshClusterNode& n) { n.m_maxParentError = -1.0f; }) == kCorrupt);
}

TEST_CASE("MeshView: the depth of the nodes is limited")
{
    CHECK(Chain(1) == kSuccess);
    CHECK(Chain(MeshClusterFormat::kMaxNodeDepth) == kSuccess);
    CHECK(Chain(MeshClusterFormat::kMaxNodeDepth + 1) == kCorrupt);
}

// Right hashes and damaged content: whatever is accepted can be walked without leaving the arrays.
TEST_CASE("Flipped bytes in the clusters never give a view that reads out of bounds")
{
    constexpr MeshSection kSections[] = {MeshSection::Clusters, MeshSection::ClusterGroups, MeshSection::ClusterNodes,
                                         MeshSection::ClusterVertices, MeshSection::ClusterTriangles};
    std::uint32_t random = 777;
    const auto next = [&random] {
        random = random * 1664525u + 1013904223u;
        return random >> 8;
    };
    for (int i = 0; i < 500; ++i)
    {
        CAPTURE(i);
        ClusterFile file(Cooked());
        const MeshSection section = kSections[i % 5];
        auto bytes = file.Read<std::uint8_t>(section);
        for (int flip = 0; flip <= i % 3; ++flip)
        {
            bytes[next() % bytes.size()] ^= static_cast<std::uint8_t>(1u << (next() % 8));
        }
        file.Replace(section, bytes);
        const std::vector<std::byte> damaged = file.Build();
        AssetBuffer buffer = AssetBuffer::Allocate(damaged.size());
        std::memcpy(buffer.GetBytes().data(), damaged.data(), damaged.size());
        MeshView view;
        if (MeshView::Open(buffer.GetBytes(), view) != kSuccess)
        {
            continue;
        }
        const MeshClusterStreams& streams = view.GetClusters();
        for (const MeshCluster& cluster : streams.m_clusters)
        {
            REQUIRE(cluster.m_firstVertex + cluster.m_vertexCount <= streams.m_vertices.size());
            REQUIRE(cluster.m_firstTriangle + cluster.m_triangleCount <= streams.m_triangles.size());
            REQUIRE(cluster.m_group < streams.m_groups.size());
        }
        for (std::size_t n = 0; n < streams.m_nodes.size(); ++n)
        {
            const MeshClusterNode& node = streams.m_nodes[n];
            const std::size_t count = node.m_isLeaf != 0 ? streams.m_groups.size() : streams.m_nodes.size();
            REQUIRE(node.m_firstChild + node.m_childCount <= count);
            REQUIRE((node.m_isLeaf != 0 || node.m_firstChild > n));
        }
    }
}
