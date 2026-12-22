#pragma once

#include <RealityCore/Formats/AssetId.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// Data of a whole font. See FontSection::Info and the units in FontFormat. Every float is finite.
struct FontInfo
{
    AssetId m_atlas; // The .dds. Not zero.
    std::uint32_t m_atlasWidth = 0; // Texels. Not zero.
    std::uint32_t m_atlasHeight = 0;
    float m_emSize = 0.0f; // Texels of the atlas for one em. Positive.

    // Texels between the values 0 and 1 of the field. Positive. On the screen it is m_distanceRange * size / m_emSize
    // pixels, and under one there is nothing left for the antialiasing.
    float m_distanceRange = 0.0f;

    float m_ascender = 0.0f; // em from the baseline to the top of the line. Positive.
    float m_descender = 0.0f; // To the bottom: negative, or zero.
    float m_lineHeight = 0.0f; // em between baselines. Positive.
    std::uint32_t m_fallbackGlyph = 0; // Position in Glyphs of the one for the characters that it does not have.
};

static_assert(sizeof(FontInfo) == 40);
static_assert(alignof(FontInfo) == 8);
static_assert(offsetof(FontInfo, m_atlasWidth) == 8);
static_assert(offsetof(FontInfo, m_emSize) == 16);
static_assert(offsetof(FontInfo, m_ascender) == 24);
static_assert(offsetof(FontInfo, m_fallbackGlyph) == 36);
static_assert(std::is_trivially_copyable_v<FontInfo> && std::is_standard_layout_v<FontInfo>);

} // namespace reality::core
