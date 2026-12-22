#pragma once

#include <cstdint>

namespace reality::core
{

// Constants of .rfont, a container of the sections in FontSection. See AssetFileHeader.
//
// The glyphs of a font at every size: their metrics, and where each one is in an atlas of multi-channel signed
// distance fields. The atlas is a .dds apart, R8G8B8A8Unorm, 2D, with one mip and without block compression, which
// breaks the edges. The distance is the median of RGB: 0.5 on the edge, more inside.
//
// Units: "em" is the size of the font, so a text of 20 pixels multiplies by 20. Relative to the pen, on the baseline,
// with +Y up. Texels of the atlas count from its top left corner, with +Y down.
//
// Source: Chlumsky, Sloup and Simecek, "Improved Corners with Multi-Channel Signed Distance Fields", CGF 37(1), 2018.
struct FontFormat
{
    static constexpr std::uint32_t kMagic = 0x544E4652; // "RFNT"
    static constexpr std::uint16_t kVersion = 1;
};

} // namespace reality::core
