#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>
#include <vector>

namespace reality::cooker
{

// The distance field of a character. See core::FontFormat.
struct GlyphBitmap
{
    std::uint32_t width = 0; // Texels, with the margin of the field. Zero for a character without a drawing.
    std::uint32_t height = 0;
    std::vector<float> rgb; // Rows from the top, in [0, 1].

    // What it covers, as core::FontGlyph::m_planeMin and m_planeMax: exactly width / emSize by height / emSize.
    glm::vec2 planeMin{0.0f};
    glm::vec2 planeMax{0.0f};
};

} // namespace reality::cooker
