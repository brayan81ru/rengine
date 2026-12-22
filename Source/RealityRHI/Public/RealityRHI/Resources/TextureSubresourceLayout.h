#pragma once

#include <nvrhi/nvrhi.h>

#include <cstdint>

namespace reality::rhi
{

// How the texels of one subresource, or of a region of it, are laid out in CPU memory without padding.
// Everything is measured in blocks, which are single texels in formats that are not compressed.
struct TextureSubresourceLayout
{
    std::uint64_t rowBytes = 0;
    std::uint32_t rowCount = 0;   // Rows of blocks in each depth slice.
    std::uint32_t sliceCount = 0; // Depth slices. 1 unless the texture is 3D.

    std::uint64_t GetSliceBytes() const noexcept { return rowBytes * rowCount; }
    std::uint64_t GetByteSize() const noexcept { return GetSliceBytes() * sliceCount; }

    // Size in texels, rounded up to whole blocks. Empty if any size is zero or the format is UNKNOWN.
    static TextureSubresourceLayout Compute(nvrhi::Format format, std::uint32_t width,
                                            std::uint32_t height, std::uint32_t depth) noexcept;

    // Of a whole mip level of one array slice. Empty if the texture does not have that level.
    static TextureSubresourceLayout ComputeMip(const nvrhi::TextureDesc& desc,
                                               std::uint32_t mipLevel) noexcept;

    bool operator==(const TextureSubresourceLayout&) const noexcept = default;
};

} // namespace reality::rhi
