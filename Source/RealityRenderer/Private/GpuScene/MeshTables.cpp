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
#include <RealityCore/Assets/MeshClusterStreams.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Resources/ResourceUploader.h>
#include <ShaderLayouts/GBuffer/Mesh.h>

#include <algorithm>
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
constexpr std::uint32_t kInitialClusterCapacity = 4096; // 256 KiB.
constexpr std::uint32_t kInitialGroupCapacity = 1024;
constexpr std::uint32_t kInitialNodeCapacity = 1024;

// What the shader assumes, see Shaders/Scene/MeshVertex.hlsli.
static_assert(sizeof(core::MeshVertexPosition) == 12 && sizeof(core::MeshVertexAttributes) == 16);
static_assert(sizeof(core::MeshVertexTexCoord) == 8 && sizeof(core::MeshVertexColor) == 4);

// isBuildInput: a BLAS is built from them.
bool CreateVertices(const RendererContext& context, const core::MeshLodStreams& streams, const std::string& name,
                    bool isBuildInput, rhi::ResourceUploader& uploader, GpuMesh::Lod& lod, GpuLodData& data)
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
    desc.isAccelStructBuildInput = isBuildInput;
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

glm::vec3 ToVector(const float (&values)[3]) noexcept
{
    return {values[0], values[1], values[2]};
}

// The vertices of the clusters and, behind, their triangles.
bool CreateClusterBuffer(const RendererContext& context, const core::MeshClusterStreams& streams,
                         const std::string& name, rhi::ResourceUploader& uploader, GpuMesh& mesh)
{
    const std::uint64_t size = std::uint64_t{streams.m_vertices.size_bytes()} + streams.m_triangles.size_bytes();
    // The shader addresses it with 32 bits.
    if (size > std::numeric_limits<std::uint32_t>::max())
    {
        REALITY_LOG(LogRenderer, Error, "{}: its {} bytes are 4 GiB or more", name, size);
        return false;
    }
    nvrhi::BufferDesc desc;
    desc.byteSize = size;
    desc.canHaveRawViews = true;
    desc.debugName = name;
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    mesh.clusterBuffer = GpuFactory::CreateBuffer(context.device, desc);
    if (!mesh.clusterBuffer || !uploader.UploadBuffer(*mesh.clusterBuffer, std::as_bytes(streams.m_vertices))
        || !uploader.UploadBuffer(*mesh.clusterBuffer, std::as_bytes(streams.m_triangles),
                                  streams.m_vertices.size_bytes()))
    {
        return false;
    }
    mesh.clusterBufferIndex = context.tables.Add(*mesh.clusterBuffer);
    return mesh.clusterBufferIndex != rhi::BindlessBufferIndex::Invalid;
}

std::vector<GpuCluster> MakeClusters(const core::MeshClusterStreams& streams)
{
    std::vector<GpuCluster> clusters;
    clusters.reserve(streams.m_clusters.size());
    const auto trianglesStart = static_cast<std::uint32_t>(streams.m_vertices.size_bytes());
    for (const core::MeshCluster& source : streams.m_clusters)
    {
        GpuCluster& cluster = clusters.emplace_back();
        cluster.boundsCenter = ToVector(source.m_boundsCenter);
        cluster.boundsRadius = source.m_boundsRadius;
        cluster.lodCenter = ToVector(source.m_lodCenter);
        cluster.lodRadius = source.m_lodRadius;
        cluster.lodError = source.m_lodError;
        for (std::uint32_t axis = 0; axis < 3; ++axis)
        {
            cluster.cone |= std::uint32_t{static_cast<std::uint8_t>(source.m_coneAxis[axis])} << (axis * 8);
        }
        cluster.cone |= std::uint32_t{static_cast<std::uint8_t>(source.m_coneCutoff)} << 24;
        cluster.verticesOffset = source.m_firstVertex * static_cast<std::uint32_t>(sizeof(std::uint32_t));
        cluster.trianglesOffset =
            trianglesStart + source.m_firstTriangle * static_cast<std::uint32_t>(sizeof(std::uint32_t));
        cluster.counts = source.m_vertexCount
            | std::uint32_t{source.m_triangleCount} << GpuCluster::kTriangleCountShift;
        cluster.submesh = source.m_submesh;
        cluster.level = source.m_level;
    }
    return clusters;
}

// firstCluster: of the mesh, in the table.
std::vector<GpuClusterGroup> MakeGroups(const core::MeshClusterStreams& streams, std::uint32_t firstCluster)
{
    std::vector<GpuClusterGroup> groups;
    groups.reserve(streams.m_groups.size());
    for (const core::MeshClusterGroup& source : streams.m_groups)
    {
        GpuClusterGroup& group = groups.emplace_back();
        group.center = ToVector(source.m_center);
        group.radius = source.m_radius;
        group.parentError = source.m_parentError;
        group.firstCluster = firstCluster + source.m_firstCluster;
        group.clusterCount = source.m_clusterCount;
    }
    return groups;
}

// firstNode and firstGroup: of the mesh, in the tables.
std::vector<GpuClusterNode> MakeNodes(const core::MeshClusterStreams& streams, std::uint32_t firstNode,
                                      std::uint32_t firstGroup)
{
    std::vector<GpuClusterNode> nodes;
    nodes.reserve(streams.m_nodes.size());
    for (const core::MeshClusterNode& source : streams.m_nodes)
    {
        GpuClusterNode& node = nodes.emplace_back();
        node.center = ToVector(source.m_center);
        node.radius = source.m_radius;
        node.maxParentError = source.m_maxParentError;
        node.firstChild = source.m_firstChild + (source.m_isLeaf != 0 ? firstGroup : firstNode);
        node.childCount = source.m_childCount;
        node.isLeaf = source.m_isLeaf;
    }
    return nodes;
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
    tables->m_groupTable = create("Cluster group table", sizeof(GpuClusterGroup), kInitialGroupCapacity, false);
    tables->m_nodeTable = create("Cluster node table", sizeof(GpuClusterNode), kInitialNodeCapacity, false);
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
        m_context.tables.Release(mesh.clusterBufferIndex);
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
        isLoaded = CreateVertices(m_context, streams, std::format("Mesh {:016x} LOD {}", id.m_value, i),
                                  m_context.isRayTracing && i == 0, uploader, lod, data);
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

    isLoaded = isLoaded && LoadClusters(id, view.GetClusters(), uploader, mesh);
    const std::optional<std::uint32_t> firstLod =
        isLoaded ? m_lodTable->Add(std::as_bytes(std::span(lods)), uploader) : std::nullopt;
    std::optional<std::uint32_t> index;
    if (firstLod)
    {
        GpuMeshData data;
        data.firstLod = *firstLod;
        data.lodCount = static_cast<std::uint32_t>(lods.size());
        if (mesh.HasClusters())
        {
            data.firstNode = mesh.nodes.first;
            data.clusterBuffer = static_cast<std::uint32_t>(mesh.clusterBufferIndex);
        }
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
    m_maxNodeDepth = std::max(m_maxNodeDepth, mesh.nodeDepth);
    m_meshes.emplace(id.m_value, std::move(mesh));
    return true;
}

bool MeshTables::LoadClusters(core::AssetId id, const core::MeshClusterStreams& streams,
                              rhi::ResourceUploader& uploader, GpuMesh& mesh)
{
    if (streams.IsEmpty())
    {
        return true;
    }
    if (!CreateClusterBuffer(m_context, streams, std::format("Mesh {:016x} clusters", id.m_value), uploader, mesh))
    {
        return false;
    }
    const auto allocate = [&uploader](GeometryPool& pool, std::size_t count, GpuMeshRange& range) {
        const std::optional<std::uint32_t> first = pool.Allocate(static_cast<std::uint32_t>(count), uploader);
        if (first)
        {
            range = {*first, static_cast<std::uint32_t>(count)};
        }
        return first.has_value();
    };
    // They fit in 32 bits: the vertices of all the clusters are fewer than that, and there are at least three in each.
    if (!allocate(*m_clusterTable, streams.m_clusters.size(), mesh.clusters)
        || !allocate(*m_groupTable, streams.m_groups.size(), mesh.groups)
        || !allocate(*m_nodeTable, streams.m_nodes.size(), mesh.nodes))
    {
        return false;
    }
    mesh.nodeDepth = streams.m_nodeDepth;
    const std::vector<GpuCluster> clusters = MakeClusters(streams);
    const std::vector<GpuClusterGroup> groups = MakeGroups(streams, mesh.clusters.first);
    const std::vector<GpuClusterNode> nodes = MakeNodes(streams, mesh.nodes.first, mesh.groups.first);
    return m_clusterTable->Write(mesh.clusters.first, std::as_bytes(std::span(clusters)), uploader)
        && m_groupTable->Write(mesh.groups.first, std::as_bytes(std::span(groups)), uploader)
        && m_nodeTable->Write(mesh.nodes.first, std::as_bytes(std::span(nodes)), uploader);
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
    m_maxNodeDepth = 0;
    for (const auto& [other, remaining] : m_meshes)
    {
        m_maxNodeDepth = std::max(m_maxNodeDepth, remaining.nodeDepth);
    }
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
    m_context.tables.Release(mesh.clusterBufferIndex);
    const auto release = [](GeometryPool& pool, const GpuMeshRange& range) {
        if (range.count != 0)
        {
            pool.Release(range.first, range.count);
        }
    };
    release(*m_clusterTable, mesh.clusters);
    release(*m_groupTable, mesh.groups);
    release(*m_nodeTable, mesh.nodes);
}

const GpuMesh* MeshTables::Find(core::AssetId id) const noexcept
{
    const auto found = m_meshes.find(id.m_value);
    return found != m_meshes.end() ? &found->second : nullptr;
}

} // namespace reality::renderer
