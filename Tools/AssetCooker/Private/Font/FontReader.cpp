#include <Font/FontReader.h>

#include <cstdint>
#include <limits>
#include <map>
#include <utility>
#include <vector>

// The implementation lives here, private to this file.
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#if defined(_MSC_VER)
#pragma warning(push, 0)
#pragma warning(disable : 4505) // Unreferenced functions of a static implementation.
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wshadow"
#endif
#include <stb_truetype.h>
#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace reality::cooker
{

namespace
{

// The kerning is asked for every pair, so the time grows with the square of this. More do not fit in the
// largest atlas with useful settings anyway.
constexpr std::size_t kMaxGlyphs = 8192;

constexpr std::uint32_t Tag(const char (&text)[5]) noexcept
{
    return (static_cast<std::uint32_t>(text[0]) << 24) | (static_cast<std::uint32_t>(text[1]) << 16) |
           (static_cast<std::uint32_t>(text[2]) << 8) | static_cast<std::uint32_t>(text[3]);
}

// Big endian reads. The caller checks the range.
std::uint32_t Read16(std::span<const std::byte> data, std::size_t offset) noexcept
{
    return (std::to_integer<std::uint32_t>(data[offset]) << 8) | std::to_integer<std::uint32_t>(data[offset + 1]);
}

std::uint32_t Read32(std::span<const std::byte> data, std::size_t offset) noexcept
{
    return (Read16(data, offset) << 16) | Read16(data, offset + 2);
}

using Tables = std::map<std::uint32_t, std::span<const std::byte>>;

bool CheckCmap(std::span<const std::byte> cmap) noexcept
{
    if (cmap.size() < 4)
    {
        return false;
    }
    const std::size_t count = Read16(cmap, 2);
    if (4 + count * 8 > cmap.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < count; ++i)
    {
        const std::uint64_t offset = Read32(cmap, 4 + i * 8 + 4);
        if (offset + 8 > cmap.size())
        {
            return false;
        }
        const std::uint32_t format = Read16(cmap, static_cast<std::size_t>(offset));
        std::uint64_t length = 0;
        if (format == 0 || format == 4 || format == 6)
        {
            length = Read16(cmap, static_cast<std::size_t>(offset) + 2);
        }
        else if (format == 12 || format == 13)
        {
            length = Read32(cmap, static_cast<std::size_t>(offset) + 4);
        }
        if (length > cmap.size() - offset)
        {
            return false;
        }
    }
    return true;
}

// What stb_truetype takes for granted: that the tables, and what they point to in each other, are inside.
const char* CheckTables(std::span<const std::byte> file, std::uint32_t& unitsPerEm)
{
    constexpr const char* kDamaged = "the font is damaged: a table is missing, too short or outside of the file";
    if (file.size() < 12)
    {
        return "not a TrueType nor OpenType font";
    }
    const std::uint32_t version = Read32(file, 0);
    if (version == Tag("ttcf"))
    {
        return "font collections (.ttc) are not supported";
    }
    if (version != 0x00010000 && version != Tag("OTTO") && version != Tag("true"))
    {
        return "not a TrueType nor OpenType font";
    }
    const std::size_t count = Read16(file, 4);
    if (12 + count * 16 > file.size())
    {
        return kDamaged;
    }
    Tables tables;
    for (std::size_t i = 0; i < count; ++i)
    {
        const std::size_t record = 12 + i * 16;
        const std::uint64_t offset = Read32(file, record + 8);
        const std::uint64_t length = Read32(file, record + 12);
        if (offset > file.size() || length > file.size() - offset)
        {
            return kDamaged;
        }
        tables.emplace(Read32(file, record),
                       file.subspan(static_cast<std::size_t>(offset), static_cast<std::size_t>(length)));
    }
    const auto table = [&tables](std::uint32_t tag) {
        const auto found = tables.find(tag);
        return found != tables.end() ? found->second : std::span<const std::byte>();
    };

    const auto head = table(Tag("head"));
    const auto hhea = table(Tag("hhea"));
    const auto maxp = table(Tag("maxp"));
    if (head.size() < 54 || hhea.size() < 36 || maxp.size() < 6 || !CheckCmap(table(Tag("cmap"))))
    {
        return kDamaged;
    }
    unitsPerEm = Read16(head, 18);
    const std::size_t glyphCount = Read16(maxp, 4);
    const std::size_t metricCount = Read16(hhea, 34);
    if (unitsPerEm < 16 || unitsPerEm > 16384 || glyphCount == 0 || metricCount == 0 || metricCount > glyphCount ||
        table(Tag("hmtx")).size() < metricCount * 4 + (glyphCount - metricCount) * 2)
    {
        return kDamaged;
    }

    // Empty in a font without drawings.
    const auto glyf = table(Tag("glyf"));
    if (!tables.contains(Tag("glyf")))
    {
        if (table(Tag("CFF ")).empty())
        {
            return kDamaged;
        }
    }
    else
    {
        const auto loca = table(Tag("loca"));
        const std::uint32_t format = Read16(head, 50);
        const std::size_t entry = format == 0 ? 2 : 4;
        if (format > 1 || loca.size() < (glyphCount + 1) * entry)
        {
            return kDamaged;
        }
        std::uint64_t previous = 0;
        for (std::size_t i = 0; i <= glyphCount; ++i)
        {
            const std::uint64_t offset =
                format == 0 ? std::uint64_t{Read16(loca, i * 2)} * 2 : std::uint64_t{Read32(loca, i * 4)};
            // A glyph with a drawing starts with a header of 10 bytes.
            if (offset < previous || offset > glyf.size() || (offset != previous && offset - previous < 10))
            {
                return kDamaged;
            }
            previous = offset;
        }
    }

    // The only subtable that stb_truetype reads.
    const auto kern = table(Tag("kern"));
    if (!kern.empty() && (kern.size() < 18 || 18 + std::size_t{Read16(kern, 10)} * 6 > kern.size()))
    {
        return kDamaged;
    }
    return nullptr;
}

std::vector<std::vector<GlyphSegment>> ReadContours(const stbtt_fontinfo& font, int glyph, double scale)
{
    stbtt_vertex* vertices = nullptr;
    const int count = stbtt_GetGlyphShape(&font, glyph, &vertices);
    std::vector<std::vector<GlyphSegment>> contours;
    std::vector<GlyphSegment> contour;
    glm::dvec2 first{0.0};
    glm::dvec2 current{0.0};
    const auto close = [&]() {
        if (contour.empty())
        {
            return;
        }
        if (current != first)
        {
            contour.push_back({.end = first});
        }
        contours.push_back(std::move(contour));
        contour.clear();
    };
    for (int i = 0; i < count; ++i)
    {
        const stbtt_vertex& vertex = vertices[i];
        const glm::dvec2 end = glm::dvec2(vertex.x, vertex.y) * scale;
        if (vertex.type == STBTT_vmove)
        {
            close();
            first = end;
            current = end;
            continue;
        }
        GlyphSegment segment;
        segment.end = end;
        if (vertex.type == STBTT_vcurve || vertex.type == STBTT_vcubic)
        {
            segment.controlCount = vertex.type == STBTT_vcurve ? 1 : 2;
            segment.control0 = glm::dvec2(vertex.cx, vertex.cy) * scale;
            if (vertex.type == STBTT_vcubic)
            {
                segment.control1 = glm::dvec2(vertex.cx1, vertex.cy1) * scale;
            }
        }
        // Without length, it has no direction: the distance field cannot use it.
        const bool empty = end == current && (segment.controlCount < 1 || segment.control0 == current) &&
                           (segment.controlCount < 2 || segment.control1 == current);
        if (!empty)
        {
            contour.push_back(segment);
            current = end;
        }
    }
    close();
    stbtt_FreeShape(&font, vertices);
    return contours;
}

} // namespace

std::optional<ImportedFont> FontReader::Read(std::span<const std::byte> file, std::span<const char32_t> characters,
                                             std::string& error)
{
    std::uint32_t unitsPerEm = 0;
    if (const char* const problem = CheckTables(file, unitsPerEm))
    {
        error = problem;
        return std::nullopt;
    }
    const auto* const data = reinterpret_cast<const unsigned char*>(file.data());
    stbtt_fontinfo font{};
    if (!stbtt_InitFont(&font, data, 0))
    {
        error = "stb_truetype cannot read the font: it needs a Unicode character map";
        return std::nullopt;
    }

    const double scale = 1.0 / unitsPerEm;
    int ascender = 0;
    int descender = 0;
    int lineGap = 0;
    stbtt_GetFontVMetrics(&font, &ascender, &descender, &lineGap);
    ImportedFont result;
    result.ascender = static_cast<float>(ascender * scale);
    result.descender = static_cast<float>(descender * scale);
    result.lineHeight = static_cast<float>((ascender - descender + lineGap) * scale);
    if (ascender <= 0 || descender > 0 || ascender - descender + lineGap <= 0)
    {
        error = "the vertical metrics of the font are not valid";
        return std::nullopt;
    }

    std::vector<int> indices; // Glyph of the font of each one of result.glyphs.
    for (const char32_t codepoint : characters)
    {
        const int index = stbtt_FindGlyphIndex(&font, static_cast<int>(codepoint));
        if (index <= 0 || index >= font.numGlyphs)
        {
            continue;
        }
        if (result.glyphs.size() == kMaxGlyphs)
        {
            error = "more than " + std::to_string(kMaxGlyphs) +
                    " characters of the font are asked for: reduce sys.Cooker.Font.Characters";
            return std::nullopt;
        }
        int advance = 0;
        int bearing = 0;
        stbtt_GetGlyphHMetrics(&font, index, &advance, &bearing);
        ImportedGlyph glyph;
        glyph.codepoint = codepoint;
        // stb_truetype reads it as signed; in the file it is not.
        glyph.advance = static_cast<float>(static_cast<std::uint16_t>(advance) * scale);
        glyph.contours = ReadContours(font, index, scale);
        result.glyphs.push_back(std::move(glyph));
        indices.push_back(index);
    }
    if (result.glyphs.empty())
    {
        error = "the font has none of the characters of sys.Cooker.Font.Characters";
        return std::nullopt;
    }

    if (font.kern != 0 || font.gpos != 0)
    {
        for (std::size_t left = 0; left < indices.size(); ++left)
        {
            for (std::size_t right = 0; right < indices.size(); ++right)
            {
                const int advance = stbtt_GetGlyphKernAdvance(&font, indices[left], indices[right]);
                if (advance != 0)
                {
                    result.kerning.push_back({static_cast<std::uint32_t>(result.glyphs[left].codepoint),
                                              static_cast<std::uint32_t>(result.glyphs[right].codepoint),
                                              static_cast<float>(advance * scale)});
                }
            }
        }
    }
    return result;
}

} // namespace reality::cooker
