#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace reality::rhi
{

// The texels of one whole subresource in CPU memory, in the format of the texture. Does not own them.
struct TextureSubresourceData
{
    std::span<const std::byte> texels;

    std::uint32_t mipLevel = 0;
    std::uint32_t arraySlice = 0; // In cubes, face + 6 * cube.

    // Bytes between the starts of consecutive rows of blocks, and of consecutive depth slices. 0 means
    // without padding, see TextureSubresourceLayout.
    std::uint64_t rowPitch = 0;
    std::uint64_t slicePitch = 0;
};

} // namespace reality::rhi
