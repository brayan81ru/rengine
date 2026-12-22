#pragma once

#include <RealityCore/Formats/FontGlyph.h>
#include <RealityCore/Formats/FontInfo.h>
#include <RealityCore/Formats/FontKerning.h>

#include <cstddef>
#include <vector>

namespace reality::cooker
{

// Writes a .rfont. See core::FontFormat.
class FontWriter
{
public:
    // Already in the order and with the rules of core::FontSection.
    static std::vector<std::byte> Write(const core::FontInfo& info, const std::vector<core::FontGlyph>& glyphs,
                                        const std::vector<core::FontKerning>& kerning);
};

} // namespace reality::cooker
