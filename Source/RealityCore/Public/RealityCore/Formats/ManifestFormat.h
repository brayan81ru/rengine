#pragma once

#include <cstdint>
#include <string_view>

namespace reality::core
{

// Constants of the asset manifest, a container of the sections in ManifestSection: the list of every
// cooked asset of a directory. See AssetFileHeader.
//
// It describes the output only. It has no dates, absolute paths nor data of the source files, so
// cooking the same content twice gives the same bytes.
struct ManifestFormat
{
    static constexpr std::uint32_t kMagic = 0x4E414D52; // "RMAN"
    static constexpr std::uint16_t kVersion = 1;
    static constexpr std::string_view kFileName = "Assets.rmanifest"; // At the root of the cooked assets.
};

} // namespace reality::core
