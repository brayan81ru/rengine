#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// A character of a font. See FontSection::Glyphs and the units in FontFormat. Every float is finite.
//
// Both rectangles have the same proportions and include the margin of the field, so they are larger than the drawing.
// Without a drawing, as the space, all of them are zero. min <= max, and the texels are inside of the atlas.
struct FontGlyph
{
    std::uint32_t m_codepoint = 0; // Unicode, neither above 0x10FFFF nor a surrogate.
    float m_advance = 0.0f; // em that the pen moves. Not negative.
    float m_planeMin[2] = {}; // em: left and bottom.
    float m_planeMax[2] = {}; // Right and top.
    float m_atlasMin[2] = {}; // Texels: left and top.
    float m_atlasMax[2] = {}; // Right and bottom.
};

static_assert(sizeof(FontGlyph) == 40);
static_assert(alignof(FontGlyph) == 4);
static_assert(offsetof(FontGlyph, m_advance) == 4);
static_assert(offsetof(FontGlyph, m_planeMin) == 8);
static_assert(offsetof(FontGlyph, m_atlasMin) == 24);
static_assert(std::is_trivially_copyable_v<FontGlyph> && std::is_standard_layout_v<FontGlyph>);

} // namespace reality::core
