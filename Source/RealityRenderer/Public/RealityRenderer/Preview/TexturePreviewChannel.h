#pragma once

#include <cstdint>

namespace reality::renderer
{

// What a TexturePreviewProxy shows of the texels. The values are those of the shader.
enum class TexturePreviewChannel : std::uint32_t
{
    Rgb = 0, // Opaque.
    Rgba = 1, // Over a checkerboard.
    Red = 2, // The single channels, in grey.
    Green = 3,
    Blue = 4,
    Alpha = 5,
    Normal = 6, // Z rebuilt from X and Y, as the materials do, and coded as n * 0.5 + 0.5.
    Count
};

} // namespace reality::renderer
