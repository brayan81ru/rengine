#pragma once

#include <cstdint>

namespace reality::assetmeta
{

// Format of the textures used as normal maps. See docs/formats/dds.md.
enum class TextureNormalFormat : std::uint8_t
{
    Auto, // BC5.
    Bc5,
    Bc7,
    Rgba8,
};

} // namespace reality::assetmeta
