#pragma once

#include <cstdint>

namespace reality::core
{

// Constants of .rmat, a container of the sections in MaterialSection. See AssetFileHeader.
//
// A material names a shader and gives values to its parameters and textures, also by name. The file
// does not know the layout of the constants of the shader, so changing it does not break materials.
struct MaterialFormat
{
    static constexpr std::uint32_t kMagic = 0x54414D52; // "RMAT"
    static constexpr std::uint16_t kVersion = 1;
};

} // namespace reality::core
