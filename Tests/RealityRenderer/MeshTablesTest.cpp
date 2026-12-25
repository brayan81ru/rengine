// The tables of the meshes and their pools, over buffers in memory.
#include "FakeBindlessTables.h"
#include "FakeBuffer.h"
#include "FakeRendererContext.h"
#include "FakeUploads.h"
#include "GpuScene/GeometryPool.h"
#include "GpuScene/MeshTables.h"
#include "ShaderTypes/GpuCluster.h"
#include "ShaderTypes/GpuClusterGroup.h"
#include "ShaderTypes/GpuClusterNode.h"
#include "ShaderTypes/GpuLodData.h"
#include "ShaderTypes/GpuMeshData.h"

#include "../RealityCore/MemoryLogSink.h"
#include "../RealityCore/ScopedLogSink.h"
#include "../RealityCore/TestAssets.h"

#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Formats/MeshCluster.h>
#include <RealityCore/Formats/MeshClusterGroup.h>
#include <RealityCore/Formats/MeshClusterNode.h>
#include <RealityCore/Formats/MeshSection.h>

#include <doctest/doctest.h>

#include <cstring>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <vector>

using namespace reality::core;
using namespace reality::renderer;

namespace
{

// TestMesh with a hierarchy of two levels of nodes if isDeep, or only the root: a cluster of its own in each group, and
// each value of the clusters different.
std::vector<std::byte> BuildWithClusters(bool isDeep)
{
    const std::uint32_t groupCount = isDeep ? 2 : 1;
    std::vector<MeshCluster> clusters(groupCount);
    std::vector<MeshClusterGroup> groups(groupCount);
    std::vector<MeshClusterNode> nodes(isDeep ? 3 : 1);
    std::vector<std::uint32_t> vertices;
    std::vector<std::uint32_t> triangles;
    for (std::uint32_t i = 0; i < groupCount; ++i)
    {
        const auto value = static_cast<float>(i);
        MeshCluster& cluster = clusters[i];
        cluster.m_boundsCenter[1] = 10.0f + value;
        cluster.m_boundsRadius = 20.0f + value;
        cluster.m_lodCenter[2] = 30.0f + value;
        cluster.m_lodRadius = 40.0f + value;
        cluster.m_lodError = 0.5f + value;
        cluster.m_coneAxis[0] = -127;
        cluster.m_coneAxis[2] = 5;
        cluster.m_coneCutoff = static_cast<std::int8_t>(i == 0 ? -3 : 127);
        cluster.m_firstVertex = i * 3;
        cluster.m_firstTriangle = i;
        cluster.m_vertexCount = 3;
        cluster.m_triangleCount = 1;
        cluster.m_level = static_cast<std::uint16_t>(i);
        cluster.m_submesh = i;
        cluster.m_group = i;
        groups[i].m_center[0] = 50.0f + value;
        groups[i].m_radius = 60.0f + value;
        groups[i].m_parentError = 70.0f + value;
        groups[i].m_firstCluster = i;
        groups[i].m_clusterCount = 1;
        vertices.insert(vertices.end(), {i, i + 1, i + 2});
        triangles.push_back(1u << 8 | (2 - i) << 16);
        MeshClusterNode& leaf = nodes[isDeep ? i + 1 : 0];
        leaf.m_radius = 80.0f + value;
        leaf.m_maxParentError = 70.0f + value;
        leaf.m_firstChild = i;
        leaf.m_childCount = 1;
        leaf.m_isLeaf = 1;
    }
    if (isDeep)
    {
        nodes[0].m_radius = 90.0f;
        nodes[0].m_maxParentError = 71.0f;
        nodes[0].m_firstChild = 1;
        nodes[0].m_childCount = 2;
    }
    AssetImage image = TestMesh().MakeImage();
    image.SetArray(MeshSection::Clusters, clusters);
    image.SetArray(MeshSection::ClusterGroups, groups);
    image.SetArray(MeshSection::ClusterNodes, nodes);
    image.SetArray(MeshSection::ClusterVertices, vertices);
    image.SetArray(MeshSection::ClusterTriangles, triangles);
    return TestMesh::Build(image);
}

template <class T>
T ReadAt(nvrhi::IBuffer* buffer, std::size_t index)
{
    const std::vector<std::byte>& bytes = static_cast<FakeBuffer*>(buffer)->bytes;
    T value{};
    REQUIRE((index + 1) * sizeof(T) <= bytes.size());
    std::memcpy(&value, bytes.data() + index * sizeof(T), sizeof(T));
    return value;
}

struct TablesFixture
{
    FakeRendererContext context;
    std::unique_ptr<MeshTables> tables = MeshTables::Create(context.Get());
    std::shared_ptr<MemoryLogSink> log = std::make_shared<MemoryLogSink>();
    ScopedLogSink scopedLog{log};

    TablesFixture()
    {
        REQUIRE(tables);
        FakeUploads::Get() = {};
    }

    bool Load(std::uint64_t id, const TestMesh& mesh = {}) { return Load(id, mesh.Build()); }

    bool Load(std::uint64_t id, const std::vector<std::byte>& bytes)
    {
        const AssetBuffer file = AssetImage::ToBuffer(bytes);
        MeshView view;
        REQUIRE(MeshView::Open(file.GetBytes(), view) == AssetReadResult::Success);
        return tables->Load(AssetId{id}, view, context.GetUploader());
    }

    // What the shaders would read is what the file has.
    void Check(std::uint64_t id) const
    {
        const GpuMesh* const mesh = tables->Find(AssetId{id});
        REQUIRE(mesh != nullptr);
        const auto data = ReadAt<GpuMeshData>(tables->GetMeshTable(), mesh->index);
        CHECK(data.firstLod == mesh->firstLod);
        CHECK(data.lodCount == mesh->lods.size());
        if (mesh->HasClusters())
        {
            CheckClusters(*mesh, data);
        }
        else
        {
            CHECK(data.firstNode == GpuMeshData::kNoClusters);
        }
        for (std::uint32_t i = 0; i < mesh->lods.size(); ++i)
        {
            const GpuMesh::Lod& lod = mesh->lods[i];
            const auto lodData = ReadAt<GpuLodData>(tables->GetLodTable(), data.firstLod + i);
            CHECK(lodData.vertexBuffer == static_cast<std::uint32_t>(lod.vertexBufferIndex));
            CHECK(lodData.error == lod.error);
            CHECK(lodData.firstSubmesh == lod.firstSubmesh);
            CHECK(lodData.submeshCount == lod.submeshCount);
            const std::uint32_t vertexCount = i == 0 ? 4 : 3; // Of TestMesh.
            CHECK(lodData.attributesOffset == vertexCount * 12);
            CHECK(lodData.texCoords1Offset == vertexCount * (12 + 16));
            CHECK(lodData.colorsOffset == vertexCount * (12 + 16 + 8));
            for (std::uint32_t index = 0; index < lod.indexCount; ++index)
            {
                CHECK(ReadAt<std::uint32_t>(tables->GetIndexBuffer(), lod.firstIndex + index) == index % vertexCount);
            }
        }
    }

    // Of BuildWithClusters: every index is the one of the tables, and every offset the one of its buffer.
    void CheckClusters(const GpuMesh& mesh, const GpuMeshData& data) const
    {
        const bool isDeep = mesh.nodes.count == 3;
        CHECK(mesh.nodeDepth == (isDeep ? 2 : 1));
        CHECK(data.firstNode == mesh.nodes.first);
        CHECK(data.clusterBuffer == static_cast<std::uint32_t>(mesh.clusterBufferIndex));
        if (isDeep)
        {
            const auto root = ReadAt<GpuClusterNode>(tables->GetNodeTable(), data.firstNode);
            CHECK(root.firstChild == data.firstNode + 1);
            CHECK(root.childCount == 2);
            CHECK(root.isLeaf == 0);
            CHECK(root.maxParentError == 71.0f);
        }
        for (std::uint32_t i = 0; i < mesh.groups.count; ++i)
        {
            CAPTURE(i);
            const auto value = static_cast<float>(i);
            const auto node =
                ReadAt<GpuClusterNode>(tables->GetNodeTable(), data.firstNode + (isDeep ? i + 1 : 0));
            CHECK(node.radius == 80.0f + value);
            CHECK(node.isLeaf == 1);
            CHECK(node.firstChild == mesh.groups.first + i);
            const auto group = ReadAt<GpuClusterGroup>(tables->GetGroupTable(), node.firstChild);
            CHECK(group.center.x == 50.0f + value);
            CHECK(group.radius == 60.0f + value);
            CHECK(group.parentError == 70.0f + value);
            CHECK(group.firstCluster == mesh.clusters.first + i);
            CHECK(group.clusterCount == 1);
            const auto cluster = ReadAt<GpuCluster>(tables->GetClusterTable(), group.firstCluster);
            CHECK(cluster.boundsCenter.y == 10.0f + value);
            CHECK(cluster.boundsRadius == 20.0f + value);
            CHECK(cluster.lodCenter.z == 30.0f + value);
            CHECK(cluster.lodRadius == 40.0f + value);
            CHECK(cluster.lodError == 0.5f + value);
            CHECK(cluster.cone == (i == 0 ? 0xFD050081u : 0x7F050081u));
            CHECK(cluster.counts == (3u | 1u << GpuCluster::kTriangleCountShift));
            CHECK(cluster.submesh == i);
            CHECK(cluster.level == i);
            CHECK(ReadAt<std::uint32_t>(mesh.clusterBuffer.Get(), cluster.verticesOffset / 4 + 2) == i + 2);
            CHECK(ReadAt<std::uint32_t>(mesh.clusterBuffer.Get(), cluster.trianglesOffset / 4)
                  == (1u << 8 | (2 - i) << 16));
        }
    }
};

} // namespace

TEST_CASE("GeometryPool: it grows with its contents, and no byte is written twice in a Submit")
{
    FakeRendererContext context;
    FakeUploads::Get() = {};
    const auto pool = GeometryPool::Create(context.Get(), "Pool", 4, 4, false);
    REQUIRE(pool);
    struct Entry
    {
        std::uint32_t first = 0;
        std::vector<std::uint32_t> values;
    };
    std::mt19937 random(3);
    std::vector<Entry> entries;
    std::uint32_t used = 0;
    for (std::uint32_t frame = 0; frame < 200; ++frame)
    {
        // Releases, and then loads.
        for (std::size_t i = 0; i < entries.size();)
        {
            if (random() % 3 == 0)
            {
                pool->Release(entries[i].first, static_cast<std::uint32_t>(entries[i].values.size()));
                used -= static_cast<std::uint32_t>(entries[i].values.size());
                entries[i] = entries.back();
                entries.pop_back();
            }
            else
            {
                ++i;
            }
        }
        for (std::uint32_t i = 0; i < 1 + frame / 10; ++i)
        {
            Entry entry;
            entry.values.assign(random() % 20 + 1, random());
            const std::optional<std::uint32_t> first =
                pool->Add(std::as_bytes(std::span(entry.values)), context.GetUploader());
            REQUIRE(first.has_value());
            entry.first = *first;
            used += static_cast<std::uint32_t>(entry.values.size());
            entries.push_back(entry);
        }
        REQUIRE(context.GetUploader().Submit());
        CHECK(pool->GetUsedCount() == used);
        for (const Entry& entry : entries)
        {
            for (std::uint32_t i = 0; i < entry.values.size(); ++i)
            {
                REQUIRE(ReadAt<std::uint32_t>(pool->Get(), entry.first + i) == entry.values[i]);
            }
        }
    }
    CHECK(FakeUploads::Get().copyCount > 3);
    CHECK(FakeUploads::Get().repeatedCount == 0);
}

TEST_CASE("GeometryPool: what fails leaves nothing behind")
{
    FakeRendererContext context;
    FakeUploads::Get() = {};
    const auto pool = GeometryPool::Create(context.Get(), "Indices", 4, 4, true);
    REQUIRE(pool);
    CHECK(pool->Get()->getDesc().isIndexBuffer);
    CHECK(pool->Get()->getDesc().initialState == nvrhi::ResourceStates::IndexBuffer);
    const std::vector<std::uint32_t> values(3);
    FakeUploads::Get().uploadsUntilFailure = 1;
    CHECK_FALSE(pool->Add(std::as_bytes(std::span(values)), context.GetUploader()).has_value());
    CHECK(pool->GetUsedCount() == 0);
    CHECK(pool->Add(std::as_bytes(std::span(values)), context.GetUploader()) == 0u);
    FakeUploads::Get() = {};
}

TEST_CASE("MeshTables: every mesh in the same buffers, also after they grow and ranges are used again")
{
    TablesFixture f;
    const std::size_t bindlessCount = FakeBindlessTables::GetBufferCount();
    for (std::uint64_t id = 1; id <= 700; ++id) // More than the initial meshes and LODs.
    {
        REQUIRE(f.Load(id));
    }
    REQUIRE(f.context.GetUploader().Submit());
    CHECK(f.tables->GetCount() == 700);
    CHECK(FakeBindlessTables::GetBufferCount() == bindlessCount + 1400);
    for (const std::uint64_t id : {1, 256, 257, 700})
    {
        CAPTURE(id);
        f.Check(id);
    }

    nvrhi::IBuffer* const indices = f.tables->GetIndexBuffer();
    const std::uint32_t index = f.tables->Find(AssetId{5})->index;
    f.tables->Release(AssetId{5});
    f.tables->Release(AssetId{5}); // Not there.
    CHECK(f.tables->Find(AssetId{5}) == nullptr);
    REQUIRE(f.Load(1000));
    REQUIRE(f.context.GetUploader().Submit());
    CHECK(f.tables->Find(AssetId{1000})->index == index);
    CHECK(f.tables->GetIndexBuffer() == indices);
    f.Check(1000);
    f.Check(6);
    CHECK(FakeUploads::Get().repeatedCount == 0);
    CHECK(f.tables->GetMaxNodeDepth() == 0);

    f.tables.reset();
    CHECK(FakeBindlessTables::GetBufferCount() == bindlessCount);
}

TEST_CASE("MeshTables: a mesh that fails at any step leaves nothing, and the next one takes its place")
{
    // 4 streams of vertices and the indices for each LOD, and the two tables.
    for (std::uint32_t upload = 1; upload <= 12; ++upload)
    {
        CAPTURE(upload);
        TablesFixture f;
        REQUIRE(f.Load(1));
        const std::size_t bindlessCount = FakeBindlessTables::GetBufferCount();
        FakeUploads::Get().uploadsUntilFailure = upload;
        CHECK_FALSE(f.Load(2));
        CHECK(FakeUploads::Get().uploadsUntilFailure == 0);
        CHECK(f.tables->Find(AssetId{2}) == nullptr);
        CHECK(FakeBindlessTables::GetBufferCount() == bindlessCount);
        REQUIRE(f.Load(3));
        CHECK(f.tables->Find(AssetId{3})->index == 1);
        CHECK(f.tables->Find(AssetId{3})->firstLod == 2);
        CHECK(f.tables->Find(AssetId{3})->lods[0].firstIndex == 9);
        CHECK(FakeUploads::Get().repeatedCount == 0);
        f.Check(1);
        f.Check(3);
    }
}

TEST_CASE("MeshTables: the clusters of every mesh point to their own places, also after the tables grow")
{
    TablesFixture f;
    const std::size_t bindlessCount = FakeBindlessTables::GetBufferCount();
    REQUIRE(f.Load(1)); // Without clusters.
    CHECK(f.tables->GetMaxNodeDepth() == 0);
    for (std::uint64_t id = 2; id <= 1500; ++id) // More nodes and groups than the initial ones.
    {
        REQUIRE(f.Load(id, BuildWithClusters(id % 3 == 0)));
    }
    REQUIRE(f.context.GetUploader().Submit());
    CHECK(f.tables->GetMaxNodeDepth() == 2);
    CHECK(FakeBindlessTables::GetBufferCount() == bindlessCount + 1500 * 2 + 1499);
    for (const std::uint64_t id : {1, 2, 3, 900, 901, 1499, 1500})
    {
        CAPTURE(id);
        f.Check(id);
    }

    // The places are used again, and the depth is that of the ones that are left.
    const std::uint32_t firstNode = f.tables->Find(AssetId{3})->nodes.first;
    f.tables->Release(AssetId{3});
    REQUIRE(f.Load(2000, BuildWithClusters(true)));
    REQUIRE(f.context.GetUploader().Submit());
    CHECK(f.tables->Find(AssetId{2000})->nodes.first == firstNode);
    f.Check(2000);
    f.Check(4);
    for (std::uint64_t id = 3; id <= 1500; id += 3)
    {
        f.tables->Release(AssetId{id});
    }
    CHECK(f.tables->GetMaxNodeDepth() == 2);
    f.tables->Release(AssetId{2000});
    CHECK(f.tables->GetMaxNodeDepth() == 1);
    CHECK(FakeUploads::Get().repeatedCount == 0);

    f.tables.reset();
    CHECK(FakeBindlessTables::GetBufferCount() == bindlessCount);
}

TEST_CASE("MeshTables: only with ray tracing, and only what a BLAS reads is an input of its build")
{
    for (const bool isRayTracing : {false, true})
    {
        CAPTURE(isRayTracing);
        const FakeRendererContext context(isRayTracing);
        FakeRendererContext uploads;
        FakeUploads::Get() = {};
        const std::unique_ptr<MeshTables> tables = MeshTables::Create(context.Get());
        REQUIRE(tables);
        const AssetBuffer file = AssetImage::ToBuffer(BuildWithClusters(true));
        MeshView view;
        REQUIRE(MeshView::Open(file.GetBytes(), view) == AssetReadResult::Success);
        REQUIRE(tables->Load(AssetId{1}, view, uploads.GetUploader()));
        const nvrhi::BufferDesc& indices = tables->GetIndexBuffer()->getDesc();
        CHECK(indices.isAccelStructBuildInput == isRayTracing);
        // Also for the shaders that read the triangle of a hit.
        CHECK(indices.structStride == (isRayTracing ? 4 : 0));
        CHECK(indices.initialState
              == (isRayTracing ? nvrhi::ResourceStates::IndexBuffer | nvrhi::ResourceStates::ShaderResource
                               : nvrhi::ResourceStates::IndexBuffer));
        const GpuMesh& mesh = *tables->Find(AssetId{1});
        CHECK(mesh.lods[0].vertexBuffer->getDesc().isAccelStructBuildInput == isRayTracing);
        CHECK(mesh.lods[0].vertexBuffer->getDesc().keepInitialState);
        CHECK_FALSE(mesh.lods[1].vertexBuffer->getDesc().isAccelStructBuildInput);
        CHECK_FALSE(mesh.clusterBuffer->getDesc().isAccelStructBuildInput);
        CHECK_FALSE(tables->GetMeshTable()->getDesc().isAccelStructBuildInput);
    }
}

TEST_CASE("MeshTables: a mesh with clusters that fails at any step leaves nothing")
{
    // 10 of the LODs, 2 of the buffer of the clusters and 3 of their tables, and the two tables of the meshes.
    for (std::uint32_t upload = 1; upload <= 17; ++upload)
    {
        CAPTURE(upload);
        TablesFixture f;
        REQUIRE(f.Load(1, BuildWithClusters(true)));
        const std::size_t bindlessCount = FakeBindlessTables::GetBufferCount();
        FakeUploads::Get().uploadsUntilFailure = upload;
        CHECK_FALSE(f.Load(2, BuildWithClusters(true)));
        CHECK(FakeUploads::Get().uploadsUntilFailure == 0);
        CHECK(f.tables->Find(AssetId{2}) == nullptr);
        CHECK(FakeBindlessTables::GetBufferCount() == bindlessCount);
        REQUIRE(f.Load(3, BuildWithClusters(true)));
        CHECK(f.tables->Find(AssetId{3})->nodes.first == 3);
        CHECK(f.tables->Find(AssetId{3})->groups.first == 2);
        CHECK(f.tables->Find(AssetId{3})->clusters.first == 2);
        f.Check(1);
        f.Check(3);
    }
}
