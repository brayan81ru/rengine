#pragma once

#include <RealityCore/Math/Glm.h>

#include <optional>
#include <string_view>

namespace reality::core
{

// Colors as text, for CVars and commands. Stateless: safe from any thread.
class ColorText
{
public:
    ColorText() = delete;

    // "#RRGGBB" or "#RRGGBBAA", in sRGB and in upper or lower case; the # is optional and the opacity defaults to FF.
    // Gives linear RGB, with the curve of IEC 61966-2-1, and the opacity as it is, not premultiplied. Empty result if
    // it is anything else.
    static std::optional<glm::vec4> Parse(std::string_view text) noexcept;
};

} // namespace reality::core
