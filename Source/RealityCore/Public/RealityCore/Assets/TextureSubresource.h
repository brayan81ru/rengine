#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace reality::core
{

// A mip of a layer of a texture. Does not own the texels: they are in the file of the TextureView.
struct TextureSubresource
{
    std::span<const std::byte> m_texels; // Without padding: m_sliceBytes * m_depth. Not aligned.
    std::uint32_t m_width = 0; // In texels, not rounded up to whole blocks.
    std::uint32_t m_height = 0;
    std::uint32_t m_depth = 0; // 1 unless the texture is 3D.
    std::uint64_t m_rowBytes = 0; // Of a row of blocks.
    std::uint64_t m_sliceBytes = 0; // Of a depth slice.
};

} // namespace reality::core
