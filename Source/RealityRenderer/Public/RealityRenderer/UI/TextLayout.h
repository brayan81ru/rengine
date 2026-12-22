#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityRenderer/UI/TextMetrics.h>
#include <RealityRenderer/UI/TextStyle.h>

#include <string_view>

namespace reality::core
{
class FontView;
}

namespace reality::renderer
{

struct UiProxy;

// Places the characters of a text, one after another from left to right, with the kerning of the font. It does not
// shape: no ligatures, right-to-left scripts nor combined marks.
//
// text: UTF-8. A byte that is not valid counts as U+FFFD, '\t' as four spaces, and the other control characters are
// skipped, except '\n'. A character that is not in the font is its fallback one.
//
// Baselines are rounded to whole pixels, so that all the lines are equally sharp. Horizontal positions are not: the
// spacing would be uneven.
//
// Stateless. Only the CPU: it may run on any thread. Allocates only what the vector grows.
class TextLayout
{
public:
    TextLayout() = delete;

    // The same as Append would return.
    static TextMetrics Measure(const core::FontView& font, std::string_view text, const TextStyle& style) noexcept;

    // Adds a quad for each character with a drawing. position: top left corner of the first line, in pixels.
    static TextMetrics Append(const core::FontView& font, std::string_view text, const glm::vec2& position,
                              const TextStyle& style, UiProxy& ui);
};

} // namespace reality::renderer
