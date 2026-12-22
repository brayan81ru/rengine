#include "Resources/MeshResources.h"

#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Resources/ResourceUploader.h>

#include <algorithm>
#include <array>
#include <format>
#include <limits>
#include <string>
#include <utility>

namespace reality::renderer
{
namespace
{

constexpr std::uint64_t kUploadAlignment = 4; // Of rhi::ResourceUploader.

// What the shader assumes, see Shaders/GBuffer/Mesh.hlsl.
static_assert(sizeof(core::MeshVertexPosition) == 12 && sizeof(core::MeshVertexAttributes) == 16);
static_assert(sizeof(core::MeshVertexTexCoord) == 8 && sizeof(core::MeshVertexColor) == 4);

bool CreateVertices(rhi::Device& device, const core::MeshLodStreams& streams, const std::string& name,
                    rhi::ResourceUploader& uploader, GpuMeshLod& lod)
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
    lod.vertexBuffer = GpuFactory::CreateBuffer(device, desc);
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
    lod.attributesOffset = static_cast<std::uint32_t>(offsets[1]);
    lod.texCoords1Offset = parts[2].empty() ? InstanceData::kNoStream : static_cast<std::uint32_t>(offsets[2]);
    lod.colorsOffset = parts[3].empty() ? InstanceData::kNoStream : static_cast<std::uint32_t>(offsets[3]);
    return true;
}

bool CreateIndices(rhi::Device& device, const core::MeshLodStreams& streams, const std::string& name,
                   rhi::ResourceUploader& uploader, GpuMeshLod& lod)
{
    const std::uint64_t size = streams.m_indices.size();
    const std::uint64_t wholeSize = size / kUploadAlignment * kUploadAlignment;

    nvrhi::BufferDesc desc;
    desc.byteSize = (size + kUploadAlignment - 1) / kUploadAlignment * kUploadAlignment;
    desc.isIndexBuffer = true;
    desc.debugName = name + " indices";
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::IndexBuffer);
    lod.indexBuffer = GpuFactory::CreateBuffer(device, desc);
    lod.indexFormat = streams.m_indexStride == 2 ? nvrhi::Format::R16_UINT : nvrhi::Format::R32_UINT;
    if (!lod.indexBuffer
        || !uploader.UploadBuffer(*lod.indexBuffer, streams.m_indices.first(static_cast<std::size_t>(wholeSize))))
    {
        return false;
    }
    if (wholeSize == size)
    {
        return true;
    }
    // An odd number of 16-bit indices: the last one, with zeros behind.
    std::array<std::byte, kUploadAlignment> last{};
    std::ranges::copy(streams.m_indices.subspan(static_cast<std::size_t>(wholeSize)), last.begin());
    return uploader.UploadBuffer(*lod.indexBuffer, last, wholeSize);
}

} // namespace

MeshResources::MeshResources(const RendererContext& context) noexcept
    : m_context(context)
{
}

MeshResources::~MeshResources()
{
    for (const auto& [id, lods] : m_meshes)
    {
        for (const GpuMeshLod& lod : lods)
        {
            m_context.tables.Release(lod.vertexBufferIndex);
        }
    }
}

bool MeshResources::Load(core::AssetId id, const core::MeshView& view, rhi::ResourceUploader& uploader)
{
    REALITY_ASSERT(!m_meshes.contains(id.m_value));

    std::vector<GpuMeshLod> lods(view.GetLods().size());
    bool isLoaded = !lods.empty();
    for (std::uint32_t i = 0; isLoaded && i < lods.size(); ++i)
    {
        GpuMeshLod& lod = lods[i];
        const core::MeshLodStreams& streams = view.GetStreams(i);
        const std::string name = std::format("Mesh {:016x} LOD {}", id.m_value, i);
        isLoaded = CreateVertices(m_context.device, streams, name, uploader, lod)
            && CreateIndices(m_context.device, streams, name, uploader, lod);
        if (isLoaded)
        {
            lod.vertexBufferIndex = m_context.tables.Add(*lod.vertexBuffer);
            isLoaded = lod.vertexBufferIndex != rhi::BindlessBufferIndex::Invalid;
            const std::span<const core::MeshSubmesh> submeshes = view.GetSubmeshes(i);
            lod.submeshes.assign(submeshes.begin(), submeshes.end());
        }
    }
    if (!isLoaded)
    {
        for (const GpuMeshLod& lod : lods)
        {
            m_context.tables.Release(lod.vertexBufferIndex);
        }
        REALITY_LOG(LogRenderer, Error, "Mesh {:016x} could not be created: it will not be drawn", id.m_value);
        return false;
    }
    m_meshes.emplace(id.m_value, std::move(lods));
    return true;
}

void MeshResources::Release(core::AssetId id)
{
    const auto found = m_meshes.find(id.m_value);
    if (found == m_meshes.end())
    {
        return;
    }
    for (const GpuMeshLod& lod : found->second)
    {
        m_context.tables.Release(lod.vertexBufferIndex);
    }
    m_meshes.erase(found);
}

std::span<const GpuMeshLod> MeshResources::Find(core::AssetId id) const noexcept
{
    const auto found = m_meshes.find(id.m_value);
    return found != m_meshes.end() ? std::span<const GpuMeshLod>(found->second) : std::span<const GpuMeshLod>();
}

} // namespace reality::renderer
