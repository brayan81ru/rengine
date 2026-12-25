#pragma once

#include <cstdint>

namespace reality::assetmeta
{

// Format of the textures whose source has floating point values, except normal maps. See docs/formats/dds.md.
enum class TextureHdrFormat : std::uint8_t
{
    Auto, // BC6H.
    Bc6h,
    Rgba16f,
};

} // namespace reality::assetmeta
