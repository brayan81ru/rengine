#pragma once

#include <cstdint>
#include <string>

namespace reality::cooker
{

// Options of the textures of a run, from the sys.Cooker.Texture.* CVars (CookSettingsCVars).
struct TextureSettings
{
    // "auto" or a format name; docs/formats/dds.md lists the recommended ones, which "auto" picks.
    std::string colorFormat = "auto"; // bc1, bc2, bc3, bc7 or rgba8. Written as sRGB.
    std::string dataFormat = "auto"; // bc1, bc2, bc3, bc4, bc5, bc7 or rgba8.
    std::string normalFormat = "auto"; // bc5, bc7 or rgba8.
    std::string hdrFormat = "auto"; // bc6h or rgba16f.
    bool generateMips = true;
    bool alphaWeightedMips = true; // Transparent texels do not bleed their color into smaller mips.
    std::uint32_t maxDimension = 16384; // Larger images are filtered down.
    std::uint64_t maxPixels = 8192ull * 8192ull; // Of a source image. Larger ones are an error.
    std::uint32_t refinePasses = 2; // Least squares passes of the block compressors.
    std::uint32_t workerCount = 0; // Compression threads. 0: one per hardware thread, roughly.
};

} // namespace reality::cooker
