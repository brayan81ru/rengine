#include "UiFont.h"

#include "../RealityCore/AllocationCounter.h"

#include <RealityRenderer/UI/TextLayout.h>
#include <RealityRenderer/UI/UiProxy.h>

#include <doctest/doctest.h>

#include <cmath>
#include <cstddef>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

using namespace reality::renderer;
using reality::core::AssetId;

namespace
{

constexpr AssetId kAtlas{7};
constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
constexpr float kInfinity = std::numeric_limits<float>::infinity();

// With one pixel for each em, so that the metrics are in em.
TextMetrics Measure(std::string_view text, float maxWidth = 0.0f)
{
    TextStyle style;
    style.size = 1.0f;
    style.maxWidth = maxWidth;
    return TextLayout::Measure(UiFont(kAtlas).Get(), text, style);
}

void CheckNear(float value, float expected)
{
    INFO(value, " instead of ", expected);
    CHECK(std::abs(value - expected) <= 1.0e-4f);
}

void CheckNear(const glm::vec2& value, const glm::vec2& expected)
{
    CheckNear(value.x, expected.x);
    CheckNear(value.y, expected.y);
}

// The characters with a drawing in each line.
std::vector<int> CountInLines(const UiProxy& ui)
{
    std::vector<int> counts;
    float last = -kInfinity;
    for (const UiQuad& quad : ui.quads)
    {
        if (quad.rect.position.y != last)
        {
            last = quad.rect.position.y;
            counts.push_back(0);
        }
        ++counts.back();
    }
    return counts;
}

} // namespace

TEST_CASE("TextLayout: the quads of a text with kerning")
{
    const UiFont font(kAtlas);
    TextStyle style;
    style.size = 16.0f;
    style.color = {0.1f, 0.2f, 0.3f, 0.4f};
    style.clip = {{1.0f, 2.0f}, {3.0f, 4.0f}};
    UiProxy ui;
    ui.quads.emplace_back(); // Kept.
    const TextMetrics metrics = TextLayout::Append(font.Get(), "AV B", {10.25f, 20.3f}, style, ui);
    REQUIRE(ui.quads.size() == 4);
    const float margin = UiFont::kMargin * 16.0f;
    // The baseline, 20.3 + 16, is rounded; the horizontal positions are not.
    const float top = 36.0f - (UiFont::kHeight + UiFont::kMargin) * 16.0f;
    const float pens[] = {0.0f, 0.625f - 0.125f, 0.625f - 0.125f + 0.5625f + 0.5f};
    for (std::size_t i = 0; i < 3; ++i)
    {
        CAPTURE(i);
        const UiQuad& quad = ui.quads[i + 1];
        CheckNear(quad.rect.position, {10.25f + pens[i] * 16.0f - margin, top});
        CheckNear(quad.rect.size, {8.0f + 2.0f * margin, 12.0f + 2.0f * margin});
        CHECK(quad.uv.position == glm::vec2(0.0f));
        CheckNear(quad.uv.size, {32.0f / 64.0f, 44.0f / 64.0f});
        CHECK(quad.clip.position == style.clip.position);
        CHECK(quad.clip.size == style.clip.size);
        CHECK(quad.color == style.color);
        CHECK(quad.texture == kAtlas);
        CHECK(quad.rotation == 0.0f);
        CheckNear(quad.distanceRange, 8.0f * 16.0f / 48.0f);
        CHECK(quad.kind == UiQuadKind::Text);
    }
    CheckNear(metrics.end, {(pens[2] + 0.6875f) * 16.0f, 0.0f});
    CheckNear(metrics.size, {metrics.end.x, 20.0f});
    CHECK(metrics.lineCount == 1);
}

TEST_CASE("TextLayout: UTF-8, and each byte that is not valid is a replacement character")
{
    CheckNear(Measure("\xC3\xA9").end.x, 0.3125f);
    CheckNear(Measure("\xE2\x82\xAC").end.x, 0.4375f);
    CheckNear(Measure("\xF0\x9F\x98\x80").end.x, 0.875f);
    CheckNear(Measure("Z").end.x, 0.75f); // Not in the font.
    CheckNear(Measure("\xEF\xBF\xBD").end.x, 0.75f);
    struct Case
    {
        std::string_view text;
        int invalid;
    };
    for (const Case& test : {Case{"\x80", 1}, Case{"\xFF", 1}, Case{"\xC3", 1}, Case{"\xE2\x82", 2},
                             Case{"\xC0\x80", 2}, Case{"\xED\xA0\x80", 3}, Case{"\xF4\x90\x80\x80", 4}})
    {
        CAPTURE(test.invalid);
        CheckNear(Measure(test.text).end.x, 0.75f * static_cast<float>(test.invalid));
        // What follows is not lost.
        CheckNear(Measure(std::string(test.text) + "W").end.x, 0.75f * static_cast<float>(test.invalid) + 1.0f);
    }
}

TEST_CASE("TextLayout: control characters")
{
    CheckNear(Measure("\t").end.x, 2.0f);
    CheckNear(Measure("A\r\x01\x7F\xC2\x85V").end.x, 0.625f - 0.125f + 0.5625f); // The kerning goes across them.
    CheckNear(Measure(std::string_view("W\0W", 3)).end.x, 2.0f);
}

TEST_CASE("TextLayout: lines")
{
    TextMetrics metrics = Measure("");
    CheckNear(metrics.size, {0.0f, 1.25f});
    CheckNear(metrics.end, {0.0f, 0.0f});
    CHECK(metrics.lineCount == 1);

    metrics = Measure("WW\r\nW\n\n");
    CheckNear(metrics.size, {2.0f, 5.0f});
    CheckNear(metrics.end, {0.0f, 3.75f});
    CHECK(metrics.lineCount == 4);
    CheckNear(Measure("A\nV").end, {0.5625f, 1.25f}); // No kerning between lines.

    // Every baseline is a whole number, wherever the text starts.
    const UiFont font(kAtlas);
    for (const float y : {0.0f, 0.4f, 7.77f, -3.3f})
    {
        for (const float size : {8.0f, 13.3f, 200.0f})
        {
            UiProxy ui;
            TextStyle style;
            style.size = size;
            TextLayout::Append(font.Get(), "W\nW\nW", {0.0f, y}, style, ui);
            REQUIRE(ui.quads.size() == 3);
            for (std::size_t line = 0; line < 3; ++line)
            {
                const float baseline =
                    ui.quads[line].rect.position.y + (UiFont::kHeight + UiFont::kMargin) * size;
                CHECK(std::abs(baseline - std::round(baseline)) < 1.0e-3f);
                CHECK(std::abs(baseline - (y + (1.0f + 1.25f * static_cast<float>(line)) * size)) <= 0.501f);
            }
        }
    }
}

TEST_CASE("TextLayout: long lines break at spaces, and long words inside")
{
    struct Case
    {
        std::string_view text;
        float maxWidth;
        std::vector<int> lines;
        float width;
        float end;
    };
    const Case cases[] = {
        {"WW WW WW", 0.0f, {6}, 7.0f, 7.0f},
        {"WW WW WW", -1.0f, {6}, 7.0f, 7.0f},
        {"WW WW WW", 7.0f, {6}, 7.0f, 7.0f}, // Exact.
        {"WW WW WW", 6.9f, {4, 2}, 4.5f, 2.0f},
        {"WW WW WW", 4.5f, {4, 2}, 4.5f, 2.0f},
        {"WW WW WW", 2.0f, {2, 2, 2}, 2.0f, 2.0f},
        {"WW    WW", 2.0f, {2, 2}, 2.0f, 2.0f}, // All the spaces stay in the first one.
        {"WW\tWW", 3.0f, {2, 2}, 2.0f, 2.0f},
        {"W WWWWW", 3.0f, {1, 3, 2}, 3.0f, 2.0f},
        {"WWWWW W", 3.5f, {3, 3}, 3.5f, 3.5f}, // The rest of the word goes on in its line.
        {"WWW", 0.1f, {1, 1, 1}, 1.0f, 1.0f}, // At least one in each line.
        {"WW\nWWW", 2.0f, {2, 2, 1}, 2.0f, 1.0f},
        {"WW\xC2\xA0WW", 3.0f, {3, 2}, 2.75f, 2.0f}, // The no-break space is one more character: here, the fallback.
    };
    const UiFont font(kAtlas);
    for (const Case& test : cases)
    {
        const std::string text(test.text);
        CAPTURE(text);
        CAPTURE(test.maxWidth);
        TextStyle style;
        style.size = 1.0f;
        style.maxWidth = test.maxWidth;
        UiProxy ui;
        const TextMetrics metrics = TextLayout::Append(font.Get(), test.text, glm::vec2(0.0f), style, ui);
        CHECK(CountInLines(ui) == test.lines);
        CHECK(metrics.lineCount == test.lines.size());
        CheckNear(metrics.size.x, test.width);
        CheckNear(metrics.end.x, test.end);
    }
}

TEST_CASE("TextLayout: a text fits in its own size, and its size only scales it")
{
    const UiFont font(kAtlas);
    const std::string_view text = "AVAVA BVAW AAVB \xC3\xA9VA\nVVAB WAV";
    const TextMetrics unit = Measure(text);
    for (float size = 8.0f; size <= 200.0f; size += 0.37f)
    {
        CAPTURE(size);
        TextStyle style;
        style.size = size;
        const TextMetrics metrics = TextLayout::Measure(font.Get(), text, style);
        CHECK(metrics.lineCount == 2);
        CHECK(std::abs(metrics.size.x - unit.size.x * size) < 0.01f);
        style.maxWidth = metrics.size.x;
        CHECK(TextLayout::Measure(font.Get(), text, style).lineCount == 2);

        style.maxWidth = 3.0f * size;
        UiProxy ui;
        const TextMetrics measured = TextLayout::Measure(font.Get(), text, style);
        const TextMetrics appended = TextLayout::Append(font.Get(), text, {5.3f, 9.1f}, style, ui);
        CHECK(measured.size == appended.size);
        CHECK(measured.end == appended.end);
        CHECK(measured.lineCount == appended.lineCount);
        CHECK(measured.size.x <= style.maxWidth);
    }
}

TEST_CASE("TextLayout: no text without a size")
{
    const UiFont font(kAtlas);
    for (const float size : {0.0f, -5.0f, kNan, kInfinity})
    {
        TextStyle style;
        style.size = size;
        UiProxy ui;
        const TextMetrics metrics = TextLayout::Append(font.Get(), "W\nW", glm::vec2(0.0f), style, ui);
        CHECK(ui.quads.empty());
        CHECK(metrics.size == glm::vec2(0.0f));
        CHECK(metrics.end == glm::vec2(0.0f));
        CHECK(metrics.lineCount == 1);
    }
}

TEST_CASE("TextLayout: measuring, and writing where there is room, allocate nothing")
{
    const UiFont font(kAtlas);
    std::string text;
    for (int i = 0; i < 500; ++i)
    {
        text += "AVA WB\t\xC3\xA9\n";
    }
    TextStyle style;
    style.maxWidth = 50.0f;
    UiProxy ui;
    TextLayout::Append(font.Get(), text, glm::vec2(0.0f), style, ui);
    const std::size_t count = ui.quads.size();
    const std::size_t before = AllocationCounter::GetCount();
    for (int frame = 0; frame < 5; ++frame)
    {
        ui.Clear();
        TextLayout::Measure(font.Get(), text, style);
        TextLayout::Append(font.Get(), text, glm::vec2(0.0f), style, ui);
    }
    CHECK(AllocationCounter::GetCount() == before);
    CHECK(ui.quads.size() == count);
}
