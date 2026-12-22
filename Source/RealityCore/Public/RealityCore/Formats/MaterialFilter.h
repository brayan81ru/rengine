#pragma once

#include <cstdint>

namespace reality::core
{

// Filtering of a texture of a material. Stored in files: append only.
enum class MaterialFilter : std::uint8_t
{
    Linear = 0, // The best that the quality settings allow, up to anisotropic.
    Nearest = 1, // For pixel art and data.
};

} // namespace reality::core
