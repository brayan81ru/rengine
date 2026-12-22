#pragma once

#include <cstdint>

namespace reality::core
{

// Constants of .rmesh, a container of the sections in MeshSection. See AssetFileHeader.
//
// Conventions, those of glTF 2.0: meters, right-handed, +Y up, counterclockwise front faces, and
// texture coordinates with the origin at the upper left corner.
// Source: https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html
struct MeshFormat
{
    static constexpr std::uint32_t kMagic = 0x48534D52; // "RMSH"
    static constexpr std::uint16_t kVersion = 1;
    static constexpr std::uint32_t kMaxLodCount = 8;
};

} // namespace reality::core
