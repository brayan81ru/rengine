#pragma once

#include <cstdint>

namespace reality::assetmeta
{

// Format of the textures used as linear data: metal, roughness, occlusion. See docs/formats/dds.md.
enum class TextureDataFormat : std::uint8_t
{
    Auto, // BC4 if only one channel is read, otherwise BC7.
    Bc1,
    Bc2,
    Bc3,
    Bc4,
    Bc5,
    Bc7,
    Rgba8,
};

} // namespace reality::assetmeta
