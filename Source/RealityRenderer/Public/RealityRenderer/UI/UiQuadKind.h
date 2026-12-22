#pragma once

#include <cstdint>

namespace reality::renderer
{

// The shader of a UiQuad.
enum class UiQuadKind : std::uint8_t
{
    Sprite, // Core_2D_Sprites_UI: the texture multiplied by the color.
    Text, // Core_Fonts_UI: the texture is the atlas of a font, see core::FontFormat.

    Count
};

} // namespace reality::renderer
