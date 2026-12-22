#pragma once

#include <cstdint>
#include <string>

namespace reality::cooker
{

// Options of the fonts of a run, from the sys.Cooker.Font.* CVars (CookSettingsCVars).
//
// The defaults keep one pixel of field on the screen down to texts of 6 pixels: distanceRange * size / emSize, see
// core::FontInfo. A larger range costs atlas, because it is the margin around each character.
struct FontSettings
{
    float emSize = 48.0f; // Texels of the atlas for one em. [16, 256].
    float distanceRange = 8.0f; // Texels. [2, 32].
    std::uint32_t maxAtlasDimension = 4096; // It uses the smallest power of two that is enough. An error if none is.

    // Code points in hexadecimal, as ranges: "20-7E,A0-FF,2026". Those that the font does not have are skipped. The
    // default one is ASCII, Latin-1, dashes, quotes, bullet, ellipsis, euro and U+FFFD.
    std::string characters = "20-7E,A0-FF,2013-2014,2018-201D,2022,2026,20AC,FFFD";
};

} // namespace reality::cooker
