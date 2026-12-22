// The tables of the meshes and their pools, over buffers in memory.
#include "FakeBindlessTables.h"
#include "FakeBuffer.h"
#include "FakeRendererContext.h"
#include "FakeUploads.h"
#include "GpuScene/GeometryPool.h"
#include "GpuScene/MeshTables.h"
#include "ShaderTypes/GpuLodData.h"
#include "ShaderTypes/GpuMeshData.h"

#include "../RealityCore/MemoryLogSink.h"
#include "../RealityCore/ScopedLogSink.h"
#include "../RealityCore/TestAssets.h"

#include <RealityCore/Assets/MeshView.h>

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

    bool Load(std::uint64_t id, const TestMesh& mesh = {})
    {
        const AssetBuffer file = AssetImage::ToBuffer(mesh.Build());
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
        CHECK(data.firstNode == GpuMeshData::kNoClusters);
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
