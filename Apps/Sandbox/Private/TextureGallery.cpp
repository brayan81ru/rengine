#include "TextureGallery.h"

#include "ProceduralTexture.h"
#include "SandboxLog.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Resources/ResourceUploader.h>
#include <RealityRHI/Resources/TextureSubresourceData.h>

#include <nvrhi/nvrhi.h>

#include <algorithm>
#include <span>

namespace reality::sandbox
{

namespace
{

core::CVar<std::int32_t> CVarTextureCount("sys.Sandbox.Texture.Count", 8, "Textures of the gallery, 1 to 64.",
                                          core::CVarFlags::StartupOnly);
core::CVar<std::int32_t> CVarTextureSize("sys.Sandbox.Texture.Size", 256, "Texels per side, 4 to 2048.",
                                         core::CVarFlags::StartupOnly);

constexpr std::int32_t kMaxCount = 64;
constexpr std::int32_t kMinSize = 4;
constexpr std::int32_t kMaxSize = 2048;

} // namespace

TextureGallery::TextureGallery(rhi::BindlessTables& tables) noexcept
    : m_tables(tables)
{
}

TextureGallery::~TextureGallery()
{
    for (const rhi::BindlessTextureIndex index : m_indices)
    {
        m_tables.Release(index);
    }
}

std::unique_ptr<TextureGallery> TextureGallery::Create(rhi::Device& device, rhi::BindlessTables& tables)
{
    const auto count = static_cast<std::uint32_t>(std::clamp(CVarTextureCount.Get(), 1, kMaxCount));
    const auto size = static_cast<std::uint32_t>(std::clamp(CVarTextureSize.Get(), kMinSize, kMaxSize));

    std::unique_ptr<TextureGallery> gallery(new TextureGallery(tables));
    rhi::ResourceUploader uploader(device);
    for (std::uint32_t number = 0; number < count; ++number)
    {
        nvrhi::TextureDesc desc;
        desc.format = nvrhi::Format::SRGBA8_UNORM;
        desc.width = size;
        desc.height = size;
        desc.debugName = "Sandbox gallery texture";
        desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
        const nvrhi::TextureHandle texture = device.GetNvrhi().createTexture(desc);

        const std::vector<ProceduralTexture::Texel> texels = ProceduralTexture::Generate(number, size);
        rhi::TextureSubresourceData data;
        data.texels = std::as_bytes(std::span(texels));
        if (!texture || !uploader.UploadTexture(*texture, data))
        {
            break;
        }
        const rhi::BindlessTextureIndex index = tables.Add(*texture);
        if (index == rhi::BindlessTextureIndex::Invalid)
        {
            break;
        }
        gallery->m_indices.push_back(index);
    }

    if (!uploader.Submit() || gallery->m_indices.empty())
    {
        REALITY_LOG(LogSandbox, Error, "The textures of the gallery could not be created");
        return nullptr;
    }
    REALITY_LOG(LogSandbox, Info, "{} textures of {}x{} in the bindless table, indices {} to {}",
                gallery->GetCount(), size, size, static_cast<std::uint32_t>(gallery->m_indices.front()),
                static_cast<std::uint32_t>(gallery->m_indices.back()));
    return gallery;
}

} // namespace reality::sandbox
