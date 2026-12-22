#include <RealityCore/Assets/FontView.h>

#include <RealityCore/Assets/AssetContainer.h>
#include <RealityCore/Formats/FontFormat.h>
#include <RealityCore/Formats/FontSection.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <tuple>

namespace reality::core
{
namespace
{

constexpr std::array kRules{
    AssetSectionRule{static_cast<std::uint32_t>(FontSection::Info), sizeof(FontInfo), 1},
    AssetSectionRule{static_cast<std::uint32_t>(FontSection::Glyphs), sizeof(FontGlyph), 1},
    AssetSectionRule{static_cast<std::uint32_t>(FontSection::Kerning), sizeof(FontKerning), 1},
};

bool IsValidInfo(const FontInfo& info, std::size_t glyphCount) noexcept
{
    for (const float value : {info.m_emSize, info.m_distanceRange, info.m_ascender, info.m_descender,
                              info.m_lineHeight})
    {
        if (!std::isfinite(value))
        {
            return false;
        }
    }
    return info.m_atlas != AssetId{} && info.m_atlasWidth != 0 && info.m_atlasHeight != 0 && info.m_emSize > 0.0f &&
           info.m_distanceRange > 0.0f && info.m_ascender > 0.0f && info.m_descender <= 0.0f &&
           info.m_lineHeight > 0.0f && info.m_fallbackGlyph < glyphCount;
}

bool IsValidGlyph(const FontGlyph& glyph, const FontInfo& info) noexcept
{
    if (glyph.m_codepoint > 0x10FFFF || (glyph.m_codepoint >= 0xD800 && glyph.m_codepoint <= 0xDFFF) ||
        !std::isfinite(glyph.m_advance) || glyph.m_advance < 0.0f)
    {
        return false;
    }
    const float size[2] = {static_cast<float>(info.m_atlasWidth), static_cast<float>(info.m_atlasHeight)};
    bool empty = true;
    bool zero = true;
    for (int axis = 0; axis < 2; ++axis)
    {
        const float planeMin = glyph.m_planeMin[axis];
        const float planeMax = glyph.m_planeMax[axis];
        const float atlasMin = glyph.m_atlasMin[axis];
        const float atlasMax = glyph.m_atlasMax[axis];
        if (!std::isfinite(planeMin) || !std::isfinite(planeMax) || !std::isfinite(atlasMin) ||
            !std::isfinite(atlasMax) || planeMin > planeMax || atlasMin > atlasMax || atlasMin < 0.0f ||
            atlasMax > size[axis])
        {
            return false;
        }
        empty = empty && (planeMin == planeMax || atlasMin == atlasMax);
        zero = zero && planeMin == 0.0f && planeMax == 0.0f && atlasMin == 0.0f && atlasMax == 0.0f;
    }
    // Without a drawing, all of them are zero.
    return !empty || zero;
}

// The order of the kerning pairs.
constexpr auto Key(const FontKerning& kerning) noexcept
{
    return std::make_tuple(kerning.m_left, kerning.m_right);
}

const FontGlyph* Find(std::span<const FontGlyph> glyphs, std::uint32_t codepoint) noexcept
{
    const auto found = std::lower_bound(glyphs.begin(), glyphs.end(), codepoint,
                                        [](const FontGlyph& glyph, std::uint32_t key) { return glyph.m_codepoint < key; });
    return found != glyphs.end() && found->m_codepoint == codepoint ? &*found : nullptr;
}

} // namespace

AssetReadResult FontView::Open(std::span<const std::byte> file, FontView& view) noexcept
{
    AssetContainer container;
    const AssetReadResult result =
        AssetContainer::Open(file, FontFormat::kMagic, FontFormat::kVersion, kRules, container);
    if (result != AssetReadResult::Success)
    {
        return result;
    }

    const auto info = container.GetArray<FontInfo>(FontSection::Info);
    FontView opened;
    opened.m_glyphs = container.GetArray<FontGlyph>(FontSection::Glyphs);
    opened.m_kerning = container.GetArray<FontKerning>(FontSection::Kerning);
    if (info.size() != 1 || opened.m_glyphs.empty() || !IsValidInfo(info.front(), opened.m_glyphs.size()))
    {
        return AssetReadResult::Corrupt;
    }
    opened.m_info = info.front();

    const FontGlyph* previousGlyph = nullptr;
    for (const FontGlyph& glyph : opened.m_glyphs)
    {
        if (!IsValidGlyph(glyph, opened.m_info) ||
            (previousGlyph != nullptr && glyph.m_codepoint <= previousGlyph->m_codepoint))
        {
            return AssetReadResult::Corrupt;
        }
        previousGlyph = &glyph;
    }
    const FontKerning* previousPair = nullptr;
    for (const FontKerning& pair : opened.m_kerning)
    {
        if (!std::isfinite(pair.m_advance) || pair.m_advance == 0.0f ||
            (previousPair != nullptr && Key(pair) <= Key(*previousPair)) ||
            Find(opened.m_glyphs, pair.m_left) == nullptr || Find(opened.m_glyphs, pair.m_right) == nullptr)
        {
            return AssetReadResult::Corrupt;
        }
        previousPair = &pair;
    }

    view = opened;
    return AssetReadResult::Success;
}

const FontGlyph& FontView::GetGlyph(char32_t codepoint) const noexcept
{
    const FontGlyph* const found = Find(m_glyphs, static_cast<std::uint32_t>(codepoint));
    return found != nullptr ? *found : m_glyphs[m_info.m_fallbackGlyph];
}

float FontView::GetKerning(char32_t left, char32_t right) const noexcept
{
    const auto key = std::make_tuple(static_cast<std::uint32_t>(left), static_cast<std::uint32_t>(right));
    const auto found = std::lower_bound(m_kerning.begin(), m_kerning.end(), key,
                                        [](const FontKerning& pair, const auto& value) { return Key(pair) < value; });
    return found != m_kerning.end() && Key(*found) == key ? found->m_advance : 0.0f;
}

} // namespace reality::core
