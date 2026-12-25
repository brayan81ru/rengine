#pragma once

#include <RealityAssetMeta/TextureColorFormat.h>
#include <RealityAssetMeta/TextureDataFormat.h>
#include <RealityAssetMeta/TextureHdrFormat.h>
#include <RealityAssetMeta/TextureNormalFormat.h>

#include <cstdint>

namespace reality::assetmeta
{

// How an image is cooked. An image may give one texture for each use, so it has the format of every use.
//
// What limits or speeds up a run and does not describe the asset is not here: sys.Cooker.Texture.MaxMegapixels, .Workers
// and sys.Cooker.MaxSourceFileMB.
struct TextureCookSettings
{
    TextureColorFormat m_colorFormat = TextureColorFormat::Auto;
    TextureDataFormat m_dataFormat = TextureDataFormat::Auto;
    TextureNormalFormat m_normalFormat = TextureNormalFormat::Auto;
    TextureHdrFormat m_hdrFormat = TextureHdrFormat::Auto;
    bool m_generateMips = true;
    bool m_alphaWeightedMips = true; // Transparent texels do not bleed their color into smaller mips.
    std::uint32_t m_maxDimension = 16384; // [1, 16384]. Larger images are halved until they fit.
    std::uint32_t m_refinePasses = 2; // [0, 16]. Least squares passes of the block compressors.

    friend bool operator==(const TextureCookSettings&, const TextureCookSettings&) = default;
};

} // namespace reality::assetmeta
