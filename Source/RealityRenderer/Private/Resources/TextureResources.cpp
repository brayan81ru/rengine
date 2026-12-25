#include "Resources/TextureResources.h"

#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "Resources/TextureFormat.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/TextureView.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Resources/ResourceUploader.h>
#include <RealityRHI/Resources/TextureSubresourceData.h>

#include <algorithm>
#include <format>

namespace reality::renderer
{
namespace
{

constexpr std::uint32_t kFacesPerCube = 6;

nvrhi::TextureDimension GetDimension(const core::TextureView& view) noexcept
{
    if (view.Is3D())
    {
        return nvrhi::TextureDimension::Texture3D;
    }
    if (view.IsCube())
    {
        return view.GetLayerCount() == kFacesPerCube ? nvrhi::TextureDimension::TextureCube
                                                     : nvrhi::TextureDimension::TextureCubeArray;
    }
    return view.GetLayerCount() == 1 ? nvrhi::TextureDimension::Texture2D : nvrhi::TextureDimension::Texture2DArray;
}

} // namespace

TextureResources::TextureResources(const RendererContext& context) noexcept
    : m_context(context)
{
}

TextureResources::~TextureResources()
{
    FreeRetired();
    for (const auto& [id, texture] : m_textures)
    {
        m_context.tables.Release(texture.index);
    }
}

bool TextureResources::Load(core::AssetId id, const core::TextureView& view, rhi::ResourceUploader& uploader)
{
    REALITY_ASSERT(!m_textures.contains(id.m_value));

    const nvrhi::Format format = TextureFormat::FromDxgi(view.GetFormat());
    const nvrhi::FormatSupport needed = nvrhi::FormatSupport::Texture | nvrhi::FormatSupport::ShaderLoad;
    if (format == nvrhi::Format::UNKNOWN
        || (m_context.device.GetNvrhi().queryFormatSupport(format) & needed) != needed)
    {
        REALITY_LOG(LogRenderer, Error, "Texture {:016x}: the device does not support the DXGI format {}", id.m_value,
                    static_cast<std::uint32_t>(view.GetFormat()));
        return false;
    }
    const std::uint32_t maxSize = m_context.device.GetCaps().maxTextureSize2D;
    if (std::max({view.GetWidth(), view.GetHeight(), view.GetDepth()}) > maxSize)
    {
        REALITY_LOG(LogRenderer, Error, "Texture {:016x}: {} x {} x {} is more than the {} texels of the device",
                    id.m_value, view.GetWidth(), view.GetHeight(), view.GetDepth(), maxSize);
        return false;
    }

    nvrhi::TextureDesc desc;
    desc.width = view.GetWidth();
    desc.height = view.GetHeight();
    desc.depth = view.GetDepth();
    desc.arraySize = view.GetLayerCount();
    desc.mipLevels = view.GetMipCount();
    desc.format = format;
    desc.dimension = GetDimension(view);
    desc.debugName = std::format("Texture {:016x}", id.m_value);
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);

    GpuTexture texture;
    texture.texture = GpuFactory::CreateTexture(m_context.device, desc);
    if (!texture.texture)
    {
        return false;
    }
    for (std::uint32_t layer = 0; layer < view.GetLayerCount(); ++layer)
    {
        for (std::uint32_t mip = 0; mip < view.GetMipCount(); ++mip)
        {
            const core::TextureSubresource source = view.GetSubresource(mip, layer);
            rhi::TextureSubresourceData data;
            data.texels = source.m_texels;
            data.mipLevel = mip;
            data.arraySlice = layer;
            data.rowPitch = source.m_rowBytes;
            data.slicePitch = source.m_sliceBytes;
            if (!uploader.UploadTexture(*texture.texture, data))
            {
                return false;
            }
        }
    }

    // The tables have no view for arrays of cubes: they are seen as arrays of faces.
    const nvrhi::TextureDimension dimension = desc.dimension == nvrhi::TextureDimension::TextureCubeArray
        ? nvrhi::TextureDimension::Texture2DArray
        : desc.dimension;
    texture.index = m_context.tables.Add(*texture.texture, nvrhi::AllSubresources, dimension);
    if (texture.index == rhi::BindlessTextureIndex::Invalid)
    {
        return false;
    }
    texture.serial = m_nextSerial++;
    m_textures.emplace(id.m_value, texture);
    return true;
}

void TextureResources::Release(core::AssetId id)
{
    const auto found = m_textures.find(id.m_value);
    if (found != m_textures.end())
    {
        m_context.tables.Release(found->second.index);
        m_textures.erase(found);
    }
}

void TextureResources::Retire(core::AssetId id)
{
    const auto found = m_textures.find(id.m_value);
    if (found != m_textures.end())
    {
        m_retired.push_back(found->second);
        m_textures.erase(found);
    }
}

void TextureResources::FreeRetired()
{
    for (const GpuTexture& texture : m_retired)
    {
        m_context.tables.Release(texture.index);
    }
    m_retired.clear();
}

const GpuTexture* TextureResources::Find(core::AssetId id) const noexcept
{
    const auto found = m_textures.find(id.m_value);
    return found != m_textures.end() ? &found->second : nullptr;
}

} // namespace reality::renderer
