#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// What two characters in a row get closer or further. See FontSection::Kerning.
struct FontKerning
{
    std::uint32_t m_left = 0; // Code points, both of them in Glyphs.
    std::uint32_t m_right = 0;
    float m_advance = 0.0f; // em added to the advance of the left one. Finite, not zero.
};

static_assert(sizeof(FontKerning) == 12);
static_assert(alignof(FontKerning) == 4);
static_assert(offsetof(FontKerning, m_advance) == 8);
static_assert(std::is_trivially_copyable_v<FontKerning> && std::is_standard_layout_v<FontKerning>);

} // namespace reality::core
