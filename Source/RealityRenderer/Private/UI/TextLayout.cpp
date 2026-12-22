#include <RealityRenderer/UI/TextLayout.h>

#include <RealityCore/Assets/FontView.h>
#include <RealityCore/Platform/Utf8.h>
#include <RealityRenderer/UI/UiProxy.h>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace reality::renderer
{
namespace
{

constexpr char32_t kInvalidCharacter = U'\uFFFD';
constexpr int kSpacesPerTab = 4;

struct Character
{
    char32_t codepoint = 0;
    std::size_t byteCount = 1;
};

// The one at the start of text, which is not empty.
Character Decode(std::string_view text) noexcept
{
    const auto lead = static_cast<unsigned char>(text.front());
    if (lead < 0x80)
    {
        return {lead, 1};
    }
    const std::size_t byteCount = lead >= 0xF0 ? 4 : (lead >= 0xE0 ? 3 : 2);
    if (byteCount > text.size() || !core::Utf8::IsValid(text.substr(0, byteCount)))
    {
        return {kInvalidCharacter, 1};
    }
    char32_t codepoint = lead & (0x7Fu >> byteCount);
    for (std::size_t i = 1; i < byteCount; ++i)
    {
        codepoint = (codepoint << 6) | (static_cast<unsigned char>(text[i]) & 0x3Fu);
    }
    return {codepoint, byteCount};
}

bool IsControl(char32_t codepoint) noexcept
{
    return codepoint < 0x20 || (codepoint >= 0x7F && codepoint < 0xA0);
}

// Moves along a line. In em, so that the breaks and the positions of a text are proportional to its size.
class Pen
{
public:
    explicit Pen(const core::FontView& font) noexcept
        : m_font(font)
    {
    }

    // Returns where the origin of the glyph is.
    float Add(const core::FontGlyph& glyph) noexcept
    {
        const float origin = m_hasPrevious ? m_x + m_font.GetKerning(m_previous, glyph.m_codepoint) : m_x;
        m_x = origin + glyph.m_advance;
        m_previous = glyph.m_codepoint;
        m_hasPrevious = true;
        return origin;
    }

    float GetX() const noexcept { return m_x; }

private:
    const core::FontView& m_font;
    float m_x = 0.0f;
    char32_t m_previous = 0;
    bool m_hasPrevious = false;
};

struct Line
{
    std::size_t end = 0; // Of its bytes.
    std::size_t next = 0; // Where the next one starts.
    float width = 0.0f; // em.
    bool isLast = false;
};

// Spaces never overflow: those at a break stay at the end of their line, without counting in its width.
Line FindLine(const core::FontView& font, std::string_view text, std::size_t start, const TextStyle& style) noexcept
{
    Pen pen(font);
    std::size_t breakEnd = start; // After the last spaces. start: there are none.
    float breakWidth = 0.0f; // Before them.
    bool isAfterSpace = false;
    bool hasCharacters = false;
    std::size_t i = start;
    while (i < text.size())
    {
        const Character character = Decode(text.substr(i));
        if (character.codepoint == U'\n')
        {
            return {i, i + 1, pen.GetX(), false};
        }
        if (character.codepoint == U' ' || character.codepoint == U'\t')
        {
            breakWidth = isAfterSpace ? breakWidth : pen.GetX();
            isAfterSpace = true;
            const core::FontGlyph& space = font.GetGlyph(U' ');
            for (int count = character.codepoint == U'\t' ? kSpacesPerTab : 1; count > 0; --count)
            {
                pen.Add(space);
            }
            breakEnd = i + character.byteCount;
        }
        else if (!IsControl(character.codepoint))
        {
            const float width = pen.GetX();
            pen.Add(font.GetGlyph(character.codepoint));
            if (style.maxWidth > 0.0f && pen.GetX() * style.size > style.maxWidth)
            {
                if (breakEnd != start)
                {
                    return {breakEnd, breakEnd, breakWidth, false};
                }
                if (hasCharacters) // At least one in each line, even if it does not fit.
                {
                    return {i, i, width, false};
                }
            }
            isAfterSpace = false;
            hasCharacters = true;
        }
        i += character.byteCount;
    }
    return {text.size(), text.size(), pen.GetX(), true};
}

// text: of one line. origin: the pen at its start, in pixels.
void AppendLine(const core::FontView& font, std::string_view text, const glm::vec2& origin, const TextStyle& style,
                UiProxy& ui)
{
    const core::FontInfo& info = font.GetInfo();
    const glm::vec2 texel(1.0f / static_cast<float>(info.m_atlasWidth), 1.0f / static_cast<float>(info.m_atlasHeight));
    Pen pen(font);
    const auto append = [&](const core::FontGlyph& glyph) {
        const float x = pen.Add(glyph);
        if (glyph.m_atlasMin[0] == glyph.m_atlasMax[0]) // Without a drawing.
        {
            return;
        }
        UiQuad& quad = ui.quads.emplace_back();
        quad.rect.position = origin + glm::vec2(x + glyph.m_planeMin[0], -glyph.m_planeMax[1]) * style.size;
        quad.rect.size =
            glm::vec2(glyph.m_planeMax[0] - glyph.m_planeMin[0], glyph.m_planeMax[1] - glyph.m_planeMin[1])
            * style.size;
        quad.uv.position = glm::vec2(glyph.m_atlasMin[0], glyph.m_atlasMin[1]) * texel;
        quad.uv.size =
            glm::vec2(glyph.m_atlasMax[0] - glyph.m_atlasMin[0], glyph.m_atlasMax[1] - glyph.m_atlasMin[1]) * texel;
        quad.clip = style.clip;
        quad.color = style.color;
        quad.texture = info.m_atlas;
        quad.distanceRange = info.m_distanceRange * style.size / info.m_emSize;
        quad.kind = UiQuadKind::Text;
    };
    for (std::size_t i = 0; i < text.size();)
    {
        const Character character = Decode(text.substr(i));
        i += character.byteCount;
        if (character.codepoint == U'\t')
        {
            for (int count = 0; count < kSpacesPerTab; ++count)
            {
                append(font.GetGlyph(U' '));
            }
        }
        else if (!IsControl(character.codepoint))
        {
            append(font.GetGlyph(character.codepoint));
        }
    }
}

// ui: nullptr only measures.
TextMetrics Layout(const core::FontView& font, std::string_view text, const glm::vec2& position,
                   const TextStyle& style, UiProxy* ui)
{
    TextMetrics metrics;
    if (!(style.size > 0.0f) || !std::isfinite(style.size))
    {
        return metrics;
    }
    const float lineHeight = font.GetInfo().m_lineHeight * style.size;
    const float firstBaseline = position.y + font.GetInfo().m_ascender * style.size;
    std::size_t start = 0;
    metrics.lineCount = 0;
    for (bool isLast = false; !isLast; ++metrics.lineCount)
    {
        const Line line = FindLine(font, text, start, style);
        metrics.end = glm::vec2(line.width * style.size, static_cast<float>(metrics.lineCount) * lineHeight);
        metrics.size.x = std::max(metrics.size.x, metrics.end.x);
        if (ui != nullptr)
        {
            AppendLine(font, text.substr(start, line.end - start),
                       glm::vec2(position.x, std::floor(firstBaseline + metrics.end.y + 0.5f)), style, *ui);
        }
        start = line.next;
        isLast = line.isLast;
    }
    metrics.size.y = static_cast<float>(metrics.lineCount) * lineHeight;
    return metrics;
}

} // namespace

TextMetrics TextLayout::Measure(const core::FontView& font, std::string_view text, const TextStyle& style) noexcept
{
    return Layout(font, text, glm::vec2(0.0f), style, nullptr);
}

TextMetrics TextLayout::Append(const core::FontView& font, std::string_view text, const glm::vec2& position,
                               const TextStyle& style, UiProxy& ui)
{
    return Layout(font, text, position, style, &ui);
}

} // namespace reality::renderer
