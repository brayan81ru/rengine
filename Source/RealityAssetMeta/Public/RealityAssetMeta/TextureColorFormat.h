#pragma once

#include <cstdint>

namespace reality::assetmeta
{

// Format of the textures used as color, written as sRGB. See docs/formats/dds.md.
enum class TextureColorFormat : std::uint8_t
{
    Auto, // BC7.
    Bc1,
    Bc2,
    Bc3,
    Bc7,
    Rgba8,
};

} // namespace reality::assetmeta
