#pragma once

#include <cstdint>

namespace reality::core
{

// Texture coordinates outside [0, 1], as the wrap modes of glTF. Stored in files: append only.
enum class MaterialAddressMode : std::uint8_t
{
    Repeat = 0,
    MirroredRepeat = 1,
    ClampToEdge = 2,
};

} // namespace reality::core
