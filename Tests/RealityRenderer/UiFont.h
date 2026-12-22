#pragma once

#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Assets/FontView.h>
#include <RealityCore/Formats/AssetId.h>

#include <array>
#include <cstdint>
#include <vector>

// A font whose characters are all the same box, from the pen and the baseline, of kWidth x kHeight em. It has "A", "B",
// "V", "W", U+E9, U+20AC, U+FFFD and U+1F600, each one with its own advance, and a space. Kerning: "AV" and "VA".
class UiFont
{
public:
    static constexpr float kWidth = 0.5f;
    static constexpr float kHeight = 0.75f;
    static constexpr float kMargin = 4.0f / 48.0f; // Of the field, around the box. em.
    static constexpr float kDistanceRange = 8.0f / 48.0f; // em.
    static constexpr float kAscender = 1.0f;
    static constexpr float kLineHeight = 1.25f;
    static constexpr float kKerningAV = -0.125f;
    static constexpr std::uint32_t kAtlasSize = 64;

    explicit UiFont(reality::core::AssetId atlas);

    const reality::core::FontView& Get() const noexcept { return m_view; }

    // RGBA8, not sRGB. The channels are the distances to the vertical sides, to the horizontal ones and to the nearest
    // of both, so their median is a box with exact corners.
    static std::vector<std::array<std::uint8_t, 4>> MakeAtlas();

private:
    reality::core::AssetBuffer m_file;
    reality::core::FontView m_view;
};
