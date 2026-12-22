#include <RealityRHI/Resources/TextureSubresourceLayout.h>

#include <algorithm>

namespace reality::rhi
{

namespace
{

std::uint32_t CountBlocks(std::uint32_t texels, std::uint32_t blockSize) noexcept
{
    return texels / blockSize + (texels % blockSize != 0 ? 1u : 0u);
}

std::uint32_t MipSize(std::uint32_t size, std::uint32_t mipLevel) noexcept
{
    return mipLevel < 32 ? std::max(size >> mipLevel, 1u) : 1u;
}

} // namespace

TextureSubresourceLayout TextureSubresourceLayout::Compute(nvrhi::Format format, std::uint32_t width,
                                                           std::uint32_t height, std::uint32_t depth) noexcept
{
    if (format == nvrhi::Format::UNKNOWN || width == 0 || height == 0 || depth == 0)
    {
        return {};
    }
    const nvrhi::FormatInfo& info = nvrhi::getFormatInfo(format);
    TextureSubresourceLayout layout;
    layout.rowBytes = std::uint64_t{CountBlocks(width, info.blockSize)} * info.bytesPerBlock;
    layout.rowCount = CountBlocks(height, info.blockSize);
    layout.sliceCount = depth;
    return layout;
}

TextureSubresourceLayout TextureSubresourceLayout::ComputeMip(const nvrhi::TextureDesc& desc,
                                                              std::uint32_t mipLevel) noexcept
{
    if (mipLevel >= desc.mipLevels)
    {
        return {};
    }
    const bool is3D = desc.dimension == nvrhi::TextureDimension::Texture3D;
    return Compute(desc.format, MipSize(desc.width, mipLevel), MipSize(desc.height, mipLevel),
                   is3D ? MipSize(desc.depth, mipLevel) : 1u);
}

} // namespace reality::rhi
