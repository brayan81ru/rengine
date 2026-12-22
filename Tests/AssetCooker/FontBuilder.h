#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

// Writes minimal TrueType fonts, so that the tests choose their glyphs, curves and kerning.
class FontBuilder
{
public:
    struct Point
    {
        std::int16_t x = 0;
        std::int16_t y = 0;
        bool onCurve = true;
    };
    using Contour = std::vector<Point>;

    static constexpr std::uint16_t kUnitsPerEm = 1000;
    static constexpr std::int16_t kAscender = 800;
    static constexpr std::int16_t kDescender = -200;
    static constexpr std::int16_t kLineGap = 100;

    // codepoint: of the basic plane, not zero nor 0xFFFF.
    void AddGlyph(std::uint16_t codepoint, std::uint16_t advance, std::vector<Contour> contours);
    // Both of them added before Build.
    void AddKerning(std::uint16_t left, std::uint16_t right, std::int16_t value);

    std::vector<std::byte> Build() const;

private:
    struct Glyph
    {
        std::uint16_t advance = 0;
        std::vector<Contour> contours;
    };

    std::map<std::uint16_t, Glyph> m_glyphs; // By code point; glyph 0 of the font is apart.
    std::map<std::pair<std::uint16_t, std::uint16_t>, std::int16_t> m_kerning;
};
