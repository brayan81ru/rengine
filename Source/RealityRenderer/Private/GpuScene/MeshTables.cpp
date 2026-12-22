#include "GpuScene/MeshTables.h"

#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/GpuCluster.h"
#include "ShaderTypes/GpuClusterGroup.h"
#include "ShaderTypes/GpuClusterNode.h"
#include "ShaderTypes/GpuLodData.h"
#include "ShaderTypes/GpuMeshData.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Resources/ResourceUploader.h>
#include <ShaderLayouts/GBuffer/Mesh.h>

#include <array>
#include <cstring>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::GBuffer::Mesh::GpuLodData::Matches<GpuLodData>());

// Elements at the start: the buffers double when they are full.
constexpr std::uint32_t kInitialIndexCapacity = 1u << 18; // 1 MiB.
constexpr std::uint32_t kInitialMeshCapacity = 256;
constexpr std::uint32_t kInitialLodCapacity = 1024;
constexpr std::uint32_t kInitialClusterCapacity = 1; // Nobody fills them before the Ticket 7.5.

// What the shader assumes, see Shaders/Scene/MeshVertex.hlsli.
static_assert(sizeof(core::MeshVertexPosition) == 12 && sizeof(core::MeshVertexAttributes) == 16);
static_assert(sizeof(core::MeshVertexTexCoord) == 8 && sizeof(core::MeshVertexColor) == 4);

bool CreateVertices(const RendererContext& context, const core::MeshLodStreams& streams, const std::string& name,
                    rhi::ResourceUploader& uploader, GpuMesh::Lod& lod, GpuLodData& data)
{
    const std::array<std::span<const std::byte>, 4> parts{
        std::as_bytes(streams.m_positions), std::as_bytes(streams.m_attributes), std::as_bytes(streams.m_texCoords1),
        std::as_bytes(streams.m_colors)};
    std::array<std::uint64_t, 4> offsets{};
    std::uint64_t size = 0;
    for (std::size_t i = 0; i < parts.size(); ++i)
    {
        offsets[i] = size;
        size += parts[i].size();
    }
    // The shader addresses it with 32 bits.
    if (size > std::numeric_limits<std::uint32_t>::max())
    {
        REALITY_LOG(LogRenderer, Error, "{}: its {} bytes of vertices are 4 GiB or more", name, size);
        return false;
    }

    nvrhi::BufferDesc desc;
    desc.byteSize = size;
    desc.canHaveRawViews = true;
    desc.debugName = name + " vertices";
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    lod.vertexBuffer = GpuFactory::CreateBuffer(context.device, desc);
    if (!lod.vertexBuffer)
    {
        return false;
    }
    for (std::size_t i = 0; i < parts.size(); ++i)
    {
        if (!uploader.UploadBuffer(*lod.vertexBuffer, parts[i], offsets[i]))
        {
            return false;
        }
    }
    lod.vertexBufferIndex = context.tables.Add(*lod.vertexBuffer);
    data.vertexBuffer = static_cast<std::uint32_t>(lod.vertexBufferIndex);
    data.attributesOffset = static_cast<std::uint32_t>(offsets[1]);
    data.texCoords1Offset = parts[2].empty() ? GpuLodData::kNoStream : static_cast<std::uint32_t>(offsets[2]);
    data.colorsOffset = parts[3].empty() ? GpuLodData::kNoStream : static_cast<std::uint32_t>(offsets[3]);
    return lod.vertexBufferIndex != rhi::BindlessBufferIndex::Invalid;
}

// All with 32 bits. MeshView::Open has checked that they are smaller than the number of vertices.
std::vector<std::uint32_t> ReadIndices(const core::MeshLodStreams& streams)
{
    std::vector<std::uint32_t> indices(streams.m_indices.size() / streams.m_indexStride);
    if (streams.m_indexStride == sizeof(std::uint32_t))
    {
        std::memcpy(indices.data(), streams.m_indices.data(), indices.size() * sizeof(std::uint32_t));
        return indices;
    }
    for (std::size_t i = 0; i < indices.size(); ++i)
    {
        std::uint16_t index = 0;
        std::memcpy(&index, streams.m_indices.data() + i * sizeof(index), sizeof(index));
        indices[i] = index;
    }
    return indices;
}

} // namespace

MeshTables::MeshTables(const RendererContext& context) noexcept
    : m_context(context)
{
}

std::unique_ptr<MeshTables> MeshTables::Create(const RendererContext& context)
{
    std::unique_ptr<MeshTables> tables(new MeshTables(context));
    const auto create = [&context](const char* name, std::size_t stride, std::uint32_t capacity, bool isIndexBuffer) {
        return GeometryPool::Create(context, name, static_cast<std::uint32_t>(stride), capacity, isIndexBuffer);
    };
    tables->m_indices = create("Mesh indices", sizeof(std::uint32_t), kInitialIndexCapacity, true);
    tables->m_meshTable = create("Mesh table", sizeof(GpuMeshData), kInitialMeshCapacity, false);
    tables->m_lodTable = create("LOD table", sizeof(GpuLodData), kInitialLodCapacity, false);
    tables->m_clusterTable = create("Cluster table", sizeof(GpuCluster), kInitialClusterCapacity, false);
    tables->m_groupTable = create("Cluster group table", sizeof(GpuClusterGroup), kInitialClusterCapacity, false);
    tables->m_nodeTable = create("Cluster node table", sizeof(GpuClusterNode), kInitialClusterCapacity, false);
    const bool isReady = tables->m_indices && tables->m_meshTable && tables->m_lodTable && tables->m_clusterTable
        && tables->m_groupTable && tables->m_nodeTable;
    return isReady ? std::move(tables) : nullptr;
}

MeshTables::~MeshTables()
{
    for (const auto& [id, mesh] : m_meshes)
    {
        for (const GpuMesh::Lod& lod : mesh.lods)
        {
            m_context.tables.Release(lod.vertexBufferIndex);
        }
    }
}

bool MeshTables::Load(core::AssetId id, const core::MeshView& view, rhi::ResourceUploader& uploader)
{
    REALITY_ASSERT(!m_meshes.contains(id.m_value));

    GpuMesh mesh;
    std::vector<GpuLodData> lods;
    bool isLoaded = !view.GetLods().empty();
    for (std::uint32_t i = 0; isLoaded && i < view.GetLods().size(); ++i)
    {
        const core::MeshLod& source = view.GetLods()[i];
        const core::MeshLodStreams& streams = view.GetStreams(i);
        GpuMesh::Lod& lod = mesh.lods.emplace_back();
        lod.error = source.m_error;
        lod.firstSubmesh = static_cast<std::uint32_t>(mesh.submeshes.size());
        lod.submeshCount = source.m_submeshCount;
        const std::span<const core::MeshSubmesh> submeshes = view.GetSubmeshes(i);
        mesh.submeshes.insert(mesh.submeshes.end(), submeshes.begin(), submeshes.end());

        GpuLodData& data = lods.emplace_back();
        data.error = lod.error;
        data.firstSubmesh = lod.firstSubmesh;
        data.submeshCount = lod.submeshCount;
        isLoaded = CreateVertices(m_context, streams, std::format("Mesh {:016x} LOD {}", id.m_value, i), uploader, lod,
                                  data);
        if (isLoaded)
        {
            const std::vector<std::uint32_t> indices = ReadIndices(streams);
            const std::optional<std::uint32_t> first = m_indices->Add(std::as_bytes(std::span(indices)), uploader);
            isLoaded = first.has_value();
            if (first)
            {
                lod.firstIndex = *first;
                lod.indexCount = static_cast<std::uint32_t>(indices.size());
            }
        }
    }

    const std::optional<std::uint32_t> firstLod =
        isLoaded ? m_lodTable->Add(std::as_bytes(std::span(lods)), uploader) : std::nullopt;
    std::optional<std::uint32_t> index;
    if (firstLod)
    {
        GpuMeshData data;
        data.firstLod = *firstLod;
        data.lodCount = static_cast<std::uint32_t>(lods.size());
        index = m_meshTable->Add(std::as_bytes(std::span(&data, 1)), uploader);
    }
    if (!index)
    {
        // Its ranges may be given to the next mesh, whose copies must not be in the same Submit.
        uploader.Submit();
        if (firstLod)
        {
            m_lodTable->Release(*firstLod, static_cast<std::uint32_t>(lods.size()));
        }
        ReleaseContents(mesh);
        REALITY_LOG(LogRenderer, Error, "Mesh {:016x} could not be created: it will not be drawn", id.m_value);
        return false;
    }
    mesh.index = *index;
    mesh.firstLod = *firstLod;
    m_meshes.emplace(id.m_value, std::move(mesh));
    return true;
}

void MeshTables::Release(core::AssetId id)
{
    const auto found = m_meshes.find(id.m_value);
    if (found == m_meshes.end())
    {
        return;
    }
    const GpuMesh& mesh = found->second;
    m_meshTable->Release(mesh.index, 1);
    m_lodTable->Release(mesh.firstLod, static_cast<std::uint32_t>(mesh.lods.size()));
    ReleaseContents(mesh);
    m_meshes.erase(found);
}

void MeshTables::ReleaseContents(const GpuMesh& mesh)
{
    for (const GpuMesh::Lod& lod : mesh.lods)
    {
        m_context.tables.Release(lod.vertexBufferIndex);
        if (lod.indexCount != 0)
        {
            m_indices->Release(lod.firstIndex, lod.indexCount);
        }
    }
}

const GpuMesh* MeshTables::Find(core::AssetId id) const noexcept
{
    const auto found = m_meshes.find(id.m_value);
    return found != m_meshes.end() ? &found->second : nullptr;
}

} // namespace reality::renderer
