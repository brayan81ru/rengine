#pragma once

#include <cstdint>

namespace reality::core
{

// AssetSectionRecord::m_type in a .rfont. Never reuse nor renumber a value: append.
// All have m_index zero and kFlagRequired.
enum class FontSection : std::uint32_t
{
    Info = 1, // One FontInfo.
    Glyphs = 2, // FontGlyph[], by strictly increasing code point. At least one.
    Kerning = 3, // FontKerning[], by strictly increasing (m_left, m_right). Absent if there is none.
};

} // namespace reality::core
