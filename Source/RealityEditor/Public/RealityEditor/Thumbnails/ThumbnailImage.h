#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reality::editor
{

// The pixels of a thumbnail, as those of engine::OffscreenImage: RGBA of 8 bits in sRGB, by rows from the top.
struct ThumbnailImage
{
    static constexpr std::uint32_t kMaxSide = 1024;

    std::uint32_t m_width = 0; // With m_height, from 1 to kMaxSide. Square, except those of the textures.
    std::uint32_t m_height = 0;
    std::vector<std::byte> m_pixels{}; // m_width * m_height * 4.
};

} // namespace reality::editor
