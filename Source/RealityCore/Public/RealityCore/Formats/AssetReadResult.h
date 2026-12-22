#pragma once

#include <cstdint>

namespace reality::core
{

// Outcome of validating the bytes of a .rmesh, .rmat, .rmanifest or .dds file. Not stored in files.
enum class AssetReadResult : std::uint8_t
{
    Success,
    WrongFormat, // Too short for a header, or wrong magic.
    UnsupportedVersion, // Another format version: cook the asset again.
    UnsupportedFeature, // Valid, but it needs a required section, flag or pixel format unknown to this build.
    Corrupt, // Wrong size or hash, or inconsistent content.
};

} // namespace reality::core
