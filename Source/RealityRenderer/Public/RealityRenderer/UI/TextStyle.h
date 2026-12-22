#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityRenderer/UI/UiRect.h>

namespace reality::renderer
{

// How a text is drawn. See TextLayout.
struct TextStyle
{
    float size = 16.0f; // Pixels of one em. Not positive: no text.
    glm::vec4 color{1.0f}; // As UiQuad::color.
    UiRect clip = UiRect::Everything();

    // Pixels. Lines break at the last space that fits, or inside of a word that does not fit in a whole line. Zero:
    // they only break at '\n'.
    float maxWidth = 0.0f;
};

} // namespace reality::renderer
