#pragma once

#include <Font/GlyphSegment.h>

#include <vector>

namespace reality::cooker
{

// A character of a source font.
struct ImportedGlyph
{
    char32_t codepoint = 0;
    float advance = 0.0f; // em.
    std::vector<std::vector<GlyphSegment>> contours; // Closed, none of them empty. Without contours: a space.
};

} // namespace reality::cooker
