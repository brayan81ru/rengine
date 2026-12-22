#pragma once

#include <Font/ImportedGlyph.h>

#include <RealityCore/Formats/FontKerning.h>

#include <vector>

namespace reality::cooker
{

// What the engine needs of a source font. The units are those of core::FontInfo.
struct ImportedFont
{
    float ascender = 0.0f;
    float descender = 0.0f;
    float lineHeight = 0.0f;
    std::vector<ImportedGlyph> glyphs; // By code point, strictly increasing. Only those that were asked for.
    std::vector<core::FontKerning> kerning; // By left and right, strictly increasing. Without zeros.
};

} // namespace reality::cooker
