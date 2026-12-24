#pragma once

#include <RealityRenderCore/RDG/RdgResource.h>

#include <nvrhi/nvrhi.h>

#include <algorithm>
#include <cstdint>

// How the graph counts subresources: mips and array slices of a texture, or the whole of a buffer or of an
// acceleration structure.
namespace reality::rendercore
{

inline std::uint32_t GetSliceCount(const RdgTextureDesc& desc) noexcept
{
    switch (desc.dimension)
    {
    case nvrhi::TextureDimension::Texture1DArray:
    case nvrhi::TextureDimension::Texture2DArray:
    case nvrhi::TextureDimension::TextureCube:
    case nvrhi::TextureDimension::TextureCubeArray:
    case nvrhi::TextureDimension::Texture2DMSArray:
        return desc.arraySize;
    default:
        return 1;
    }
}

inline std::uint32_t GetSubresourceCount(const RdgResource& resource) noexcept
{
    return resource.type != RdgResourceType::Texture
               ? 1u
               : resource.texture.mipLevels * GetSliceCount(resource.texture);
}

// Unlike TextureSubresourceSet::resolve of NVRHI, "all" also works from a base other than zero. An empty
// count means that the set is outside of the texture.
inline nvrhi::TextureSubresourceSet ResolveSubresources(const nvrhi::TextureSubresourceSet& set,
                                                        const RdgTextureDesc& desc) noexcept
{
    const std::uint32_t slices = GetSliceCount(desc);
    const bool isArray = slices > 1;
    const std::uint32_t mip = std::min(set.baseMipLevel, desc.mipLevels);
    const std::uint32_t slice = isArray ? std::min(set.baseArraySlice, slices) : 0u;
    return nvrhi::TextureSubresourceSet(mip, std::min(set.numMipLevels, desc.mipLevels - mip), slice,
                                        isArray ? std::min(set.numArraySlices, slices - slice) : 1u);
}

// Calls function with the index of each subresource of an access, and its mip level and slice.
template <typename Function>
void ForEachSubresource(const RdgResource& resource, const nvrhi::TextureSubresourceSet& set,
                        Function&& function)
{
    if (resource.type != RdgResourceType::Texture)
    {
        function(0u, 0u, 0u);
        return;
    }
    for (std::uint32_t mip = set.baseMipLevel; mip < set.baseMipLevel + set.numMipLevels; ++mip)
    {
        for (std::uint32_t slice = set.baseArraySlice; slice < set.baseArraySlice + set.numArraySlices; ++slice)
        {
            function(mip + slice * resource.texture.mipLevels, mip, slice);
        }
    }
}

} // namespace reality::rendercore
