#pragma once

#include <cstdint>

namespace reality::cooker
{

// How the materials use an image. Each use of an image gives its own texture, in this order of
// preference for the name without suffix.
enum class TextureVariant : std::uint8_t
{
    Color, // sRGB, linear if the image is floating point.
    Data, // Linear values.
    Normal, // Tangent space normals, +Y up.
};

} // namespace reality::cooker
