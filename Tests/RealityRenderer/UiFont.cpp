#include "UiFont.h"

#include "../RealityCore/AssetImage.h"

#include <RealityCore/Formats/FontFormat.h>
#include <RealityCore/Formats/FontSection.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>

using namespace reality::core;

namespace
{

constexpr float kEm = 48.0f;
constexpr float kMarginTexels = UiFont::kMargin * kEm;
constexpr float kGlyphWidth = UiFont::kWidth * kEm + 2.0f * kMarginTexels;
constexpr float kGlyphHeight = UiFont::kHeight * kEm + 2.0f * kMarginTexels;

FontGlyph MakeGlyph(std::uint32_t codepoint, float advance)
{
    return {codepoint,
            advance,
            {-UiFont::kMargin, -UiFont::kMargin},
            {UiFont::kWidth + UiFont::kMargin, UiFont::kHeight + UiFont::kMargin},
            {0.0f, 0.0f},
            {kGlyphWidth, kGlyphHeight}};
}

} // namespace

UiFont::UiFont(AssetId atlas)
{
    FontInfo info;
    info.m_atlas = atlas;
    info.m_atlasWidth = info.m_atlasHeight = kAtlasSize;
    info.m_emSize = kEm;
    info.m_distanceRange = kDistanceRange * kEm;
    info.m_ascender = kAscender;
    info.m_descender = -0.25f;
    info.m_lineHeight = kLineHeight;
    info.m_fallbackGlyph = 7;
    const std::vector<FontGlyph> glyphs{
        {0x20, 0.5f, {}, {}, {}, {}}, MakeGlyph('A', 0.625f),     MakeGlyph('B', 0.6875f),
        MakeGlyph('V', 0.5625f),      MakeGlyph('W', 1.0f),       MakeGlyph(0xE9, 0.3125f),
        MakeGlyph(0x20AC, 0.4375f),   MakeGlyph(0xFFFD, 0.75f),   MakeGlyph(0x1F600, 0.875f),
    };
    AssetImage image;
    image.SetArray(FontSection::Info, std::vector<FontInfo>{info});
    image.SetArray(FontSection::Glyphs, glyphs);
    image.SetArray(FontSection::Kerning, std::vector<FontKerning>{{'A', 'V', kKerningAV}, {'V', 'A', -0.0625f}});
    m_file = AssetImage::ToBuffer(image.Build(FontFormat::kMagic, FontFormat::kVersion));
    REQUIRE(FontView::Open(m_file.GetBytes(), m_view) == AssetReadResult::Success);
}

std::vector<std::array<std::uint8_t, 4>> UiFont::MakeAtlas()
{
    std::vector<std::array<std::uint8_t, 4>> texels(std::size_t{kAtlasSize} * kAtlasSize, {0, 0, 0, 255});
    const auto encode = [](float distance) {
        const float value = std::clamp(distance / (kDistanceRange * kEm) + 0.5f, 0.0f, 1.0f);
        return static_cast<std::uint8_t>(std::lround(value * 255.0f));
    };
    for (std::uint32_t row = 0; row < static_cast<std::uint32_t>(kGlyphHeight); ++row)
    {
        for (std::uint32_t column = 0; column < static_cast<std::uint32_t>(kGlyphWidth); ++column)
        {
            const float x = static_cast<float>(column) + 0.5f - kMarginTexels;
            const float y = static_cast<float>(row) + 0.5f - kMarginTexels;
            const float dx = std::min(x, kWidth * kEm - x);
            const float dy = std::min(y, kHeight * kEm - y);
            texels[std::size_t{row} * kAtlasSize + column] = {encode(dx), encode(dy), encode(std::min(dx, dy)), 255};
        }
    }
    return texels;
}
