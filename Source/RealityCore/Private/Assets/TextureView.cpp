#include <RealityCore/Assets/TextureView.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/DxgiFormatInfo.h>
#include <RealityCore/Formats/DdsFileHeader.h>

#include <algorithm>
#include <bit>
#include <cstring>

namespace reality::core
{
namespace
{

// Sizes of a mip, computed in 64 bits. The limits of DdsFileHeader keep them far from overflowing.
struct MipLayout
{
    std::uint32_t m_width = 0;
    std::uint32_t m_height = 0;
    std::uint32_t m_depth = 0;
    std::uint64_t m_rowBytes = 0;
    std::uint64_t m_sliceBytes = 0;
};

MipLayout GetMipLayout(const DxgiFormatInfo& format, std::uint32_t width, std::uint32_t height, std::uint32_t depth,
                       std::uint32_t mip) noexcept
{
    MipLayout layout;
    layout.m_width = std::max(1u, width >> mip);
    layout.m_height = std::max(1u, height >> mip);
    layout.m_depth = std::max(1u, depth >> mip);
    const std::uint32_t extent = format.m_blockExtent;
    layout.m_rowBytes = std::uint64_t{(layout.m_width + extent - 1) / extent} * format.m_blockBytes;
    layout.m_sliceBytes = layout.m_rowBytes * ((layout.m_height + extent - 1) / extent);
    return layout;
}

} // namespace

AssetReadResult TextureView::Open(std::span<const std::byte> file, TextureView& view) noexcept
{
    DdsFileHeader header;
    if (file.size() < sizeof(header))
    {
        return AssetReadResult::WrongFormat;
    }
    std::memcpy(&header, file.data(), sizeof(header));
    const DdsHeader& dds = header.m_header;
    const DdsHeaderDxt10& dxt10 = header.m_headerDxt10;
    if (header.m_magic != DdsFileHeader::kMagic || dds.m_size != sizeof(DdsHeader) ||
        dds.m_pixelFormat.m_size != sizeof(DdsPixelFormat) ||
        (dds.m_pixelFormat.m_flags & DdsPixelFormat::kFlagFourCc) == 0 ||
        dds.m_pixelFormat.m_fourCc != DdsPixelFormat::kFourCcDx10)
    {
        return AssetReadResult::WrongFormat;
    }

    const DxgiFormatInfo format = DxgiFormatInfo::Get(dxt10.m_format);
    const bool is3D = dxt10.m_resourceDimension == DdsHeaderDxt10::kDimensionTexture3D;
    if (format.m_blockBytes == 0 || (!is3D && dxt10.m_resourceDimension != DdsHeaderDxt10::kDimensionTexture2D))
    {
        return AssetReadResult::UnsupportedFeature;
    }

    const bool isCube = (dxt10.m_miscFlag & DdsHeaderDxt10::kMiscTextureCube) != 0;
    const std::uint32_t limit = is3D ? DdsFileHeader::kMaxDimension3D : DdsFileHeader::kMaxDimension2D;
    const std::uint32_t depth = is3D ? dds.m_depth : 1;
    if (dds.m_width == 0 || dds.m_width > limit || dds.m_height == 0 || dds.m_height > limit || depth == 0 ||
        depth > DdsFileHeader::kMaxDimension3D || (is3D && (dxt10.m_arraySize != 1 || isCube)))
    {
        return AssetReadResult::Corrupt;
    }
    const std::uint64_t layers = std::uint64_t{dxt10.m_arraySize} * (isCube ? 6u : 1u);
    if (layers == 0 || layers > DdsFileHeader::kMaxArrayLayers || (isCube && dds.m_width != dds.m_height))
    {
        return AssetReadResult::Corrupt;
    }
    // bit_width is floor(log2(n)) + 1.
    const std::uint32_t largest = std::max({dds.m_width, dds.m_height, depth});
    if (dds.m_mipCount == 0 || dds.m_mipCount > static_cast<std::uint32_t>(std::bit_width(largest)))
    {
        return AssetReadResult::Corrupt;
    }

    std::uint64_t layerBytes = 0;
    for (std::uint32_t mip = 0; mip < dds.m_mipCount; ++mip)
    {
        const MipLayout layout = GetMipLayout(format, dds.m_width, dds.m_height, depth, mip);
        layerBytes += layout.m_sliceBytes * layout.m_depth;
    }
    if (layerBytes * layers != file.size() - sizeof(header))
    {
        return AssetReadResult::Corrupt;
    }

    TextureView opened;
    opened.m_texels = file.subspan(sizeof(header));
    opened.m_layerBytes = layerBytes;
    opened.m_format = dxt10.m_format;
    opened.m_width = dds.m_width;
    opened.m_height = dds.m_height;
    opened.m_depth = depth;
    opened.m_mipCount = dds.m_mipCount;
    opened.m_layerCount = static_cast<std::uint32_t>(layers);
    opened.m_alphaMode = dxt10.m_miscFlags2 <= DdsHeaderDxt10::kAlphaModeCustom ? dxt10.m_miscFlags2
                                                                                : DdsHeaderDxt10::kAlphaModeUnknown;
    opened.m_isCube = isCube;
    opened.m_is3D = is3D;
    view = opened;
    return AssetReadResult::Success;
}

TextureSubresource TextureView::GetSubresource(std::uint32_t mip, std::uint32_t layer) const noexcept
{
    REALITY_ASSERT(mip < m_mipCount && layer < m_layerCount);
    const DxgiFormatInfo format = DxgiFormatInfo::Get(m_format);
    std::uint64_t offset = m_layerBytes * layer;
    for (std::uint32_t previous = 0; previous < mip; ++previous)
    {
        const MipLayout layout = GetMipLayout(format, m_width, m_height, m_depth, previous);
        offset += layout.m_sliceBytes * layout.m_depth;
    }
    const MipLayout layout = GetMipLayout(format, m_width, m_height, m_depth, mip);
    TextureSubresource subresource;
    subresource.m_texels = m_texels.subspan(static_cast<std::size_t>(offset),
                                            static_cast<std::size_t>(layout.m_sliceBytes * layout.m_depth));
    subresource.m_width = layout.m_width;
    subresource.m_height = layout.m_height;
    subresource.m_depth = layout.m_depth;
    subresource.m_rowBytes = layout.m_rowBytes;
    subresource.m_sliceBytes = layout.m_sliceBytes;
    return subresource;
}

} // namespace reality::core
