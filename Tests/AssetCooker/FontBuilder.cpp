#include "FontBuilder.h"

#include <bit>
#include <string>
#include <utility>

namespace
{

using Bytes = std::vector<std::byte>;

void Put16(Bytes& out, std::uint32_t value)
{
    out.push_back(static_cast<std::byte>((value >> 8) & 0xFF));
    out.push_back(static_cast<std::byte>(value & 0xFF));
}

void Put32(Bytes& out, std::uint32_t value)
{
    Put16(out, value >> 16);
    Put16(out, value & 0xFFFF);
}

void PutSigned(Bytes& out, std::int32_t value)
{
    Put16(out, static_cast<std::uint16_t>(value));
}

// searchRange, entrySelector and rangeShift of the binary searched tables.
void PutSearch(Bytes& out, std::uint32_t count, std::uint32_t size)
{
    const std::uint32_t power = std::bit_floor(count);
    Put16(out, power * size);
    Put16(out, static_cast<std::uint32_t>(std::bit_width(power) - 1));
    Put16(out, (count - power) * size);
}

} // namespace

void FontBuilder::AddGlyph(std::uint16_t codepoint, std::uint16_t advance, std::vector<Contour> contours)
{
    m_glyphs[codepoint] = {advance, std::move(contours)};
}

void FontBuilder::AddKerning(std::uint16_t left, std::uint16_t right, std::int16_t value)
{
    m_kerning[{left, right}] = value;
}

std::vector<std::byte> FontBuilder::Build() const
{
    const auto glyphCount = static_cast<std::uint32_t>(m_glyphs.size() + 1);
    std::map<std::uint16_t, std::uint16_t> indices;
    Bytes glyf;
    Bytes loca;
    Bytes hmtx;
    Put16(loca, 0);
    Put16(loca, 0); // Glyph 0, without drawing.
    Put16(hmtx, 500);
    Put16(hmtx, 0);
    for (const auto& [codepoint, glyph] : m_glyphs)
    {
        indices.emplace(codepoint, static_cast<std::uint16_t>(indices.size() + 1));
        Put16(hmtx, glyph.advance);
        Put16(hmtx, 0);
        if (!glyph.contours.empty())
        {
            PutSigned(glyf, static_cast<std::int32_t>(glyph.contours.size()));
            for (int i = 0; i < 4; ++i)
            {
                Put16(glyf, 0); // Bounds, which nothing reads.
            }
            std::uint32_t points = 0;
            for (const Contour& contour : glyph.contours)
            {
                points += static_cast<std::uint32_t>(contour.size());
                Put16(glyf, points - 1);
            }
            Put16(glyf, 0); // Instructions.
            for (const Contour& contour : glyph.contours)
            {
                for (const Point& point : contour)
                {
                    glyf.push_back(std::byte{point.onCurve ? std::uint8_t{1} : std::uint8_t{0}});
                }
            }
            for (const bool isX : {true, false}) // Deltas of 16 bits.
            {
                std::int32_t previous = 0;
                for (const Contour& contour : glyph.contours)
                {
                    for (const Point& point : contour)
                    {
                        const std::int32_t value = isX ? point.x : point.y;
                        PutSigned(glyf, value - previous);
                        previous = value;
                    }
                }
            }
            if (glyf.size() % 2 != 0)
            {
                glyf.push_back({});
            }
        }
        Put16(loca, static_cast<std::uint32_t>(glyf.size() / 2));
    }

    Bytes head(54);
    head[18] = std::byte{kUnitsPerEm >> 8};
    head[19] = std::byte{kUnitsPerEm & 0xFF};

    Bytes hhea;
    Put32(hhea, 0x00010000);
    PutSigned(hhea, kAscender);
    PutSigned(hhea, kDescender);
    PutSigned(hhea, kLineGap);
    hhea.resize(34);
    Put16(hhea, glyphCount);

    Bytes maxp;
    Put32(maxp, 0x00005000);
    Put16(maxp, glyphCount);

    // Format 4 with one segment per character and the final one.
    const auto segments = static_cast<std::uint32_t>(indices.size() + 1);
    Bytes cmap;
    Put16(cmap, 0);
    Put16(cmap, 1);
    Put16(cmap, 3);
    Put16(cmap, 1);
    Put32(cmap, 12);
    Put16(cmap, 4);
    Put16(cmap, 16 + segments * 8);
    Put16(cmap, 0);
    Put16(cmap, segments * 2);
    PutSearch(cmap, segments, 2);
    for (int array = 0; array < 2; ++array) // endCode and startCode.
    {
        for (const auto& [codepoint, index] : indices)
        {
            Put16(cmap, codepoint);
        }
        Put16(cmap, 0xFFFF);
        if (array == 0)
        {
            Put16(cmap, 0);
        }
    }
    for (const auto& [codepoint, index] : indices)
    {
        Put16(cmap, static_cast<std::uint16_t>(index - codepoint));
    }
    Put16(cmap, 1);
    cmap.resize(cmap.size() + segments * 2); // idRangeOffset.

    std::vector<std::pair<std::string, Bytes>> tables = {
        {"cmap", cmap}, {"glyf", glyf}, {"head", head}, {"hhea", hhea}, {"hmtx", hmtx}};
    if (!m_kerning.empty())
    {
        Bytes kern;
        Put16(kern, 0);
        Put16(kern, 1);
        Put16(kern, 0);
        Put16(kern, static_cast<std::uint32_t>(14 + m_kerning.size() * 6));
        Put16(kern, 1); // Horizontal.
        Put16(kern, static_cast<std::uint32_t>(m_kerning.size()));
        PutSearch(kern, static_cast<std::uint32_t>(m_kerning.size()), 6);
        for (const auto& [pair, value] : m_kerning) // Code points and indices have the same order.
        {
            Put16(kern, indices.at(pair.first));
            Put16(kern, indices.at(pair.second));
            PutSigned(kern, value);
        }
        tables.emplace_back("kern", kern);
    }
    tables.emplace_back("loca", loca);
    tables.emplace_back("maxp", maxp);

    Bytes file;
    Put32(file, 0x00010000);
    Put16(file, static_cast<std::uint32_t>(tables.size()));
    PutSearch(file, static_cast<std::uint32_t>(tables.size()), 16);
    std::size_t offset = 12 + tables.size() * 16;
    for (const auto& [tag, data] : tables)
    {
        for (const char c : tag)
        {
            file.push_back(static_cast<std::byte>(c));
        }
        Put32(file, 0);
        Put32(file, static_cast<std::uint32_t>(offset));
        Put32(file, static_cast<std::uint32_t>(data.size()));
        offset += (data.size() + 3) / 4 * 4;
    }
    for (const auto& [tag, data] : tables)
    {
        file.insert(file.end(), data.begin(), data.end());
        file.resize((file.size() + 3) / 4 * 4);
    }
    return file;
}
