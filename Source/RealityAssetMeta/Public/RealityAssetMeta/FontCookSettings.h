#pragma once

#include <cstdint>
#include <string>

namespace reality::assetmeta
{

// How the atlas of distance fields of a font is cooked. The defaults keep one pixel of field on the screen down to texts
// of 6 pixels: distanceRange * size / emSize, see core::FontInfo.
struct FontCookSettings
{
    float m_emSize = 48.0f; // [16, 256]. Texels of the atlas for one em.
    float m_distanceRange = 8.0f; // [2, 32]. Texels.
    std::uint32_t m_maxAtlasDimension = 4096; // [64, 16384].

    // Code points in hexadecimal, as ranges. Those that the font does not have are skipped.
    std::string m_characters = "20-7E,A0-FF,2013-2014,2018-201D,2022,2026,20AC,FFFD";

    friend bool operator==(const FontCookSettings&, const FontCookSettings&) = default;
};

} // namespace reality::assetmeta
