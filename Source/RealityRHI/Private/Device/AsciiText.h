#pragma once

#include <string_view>

namespace reality::rhi
{

// Comparisons that ignore the case of ASCII letters only, whatever the locale.
struct AsciiText
{
    static bool EqualsIgnoreCase(std::string_view a, std::string_view b) noexcept;

    // An empty part is contained in any text.
    static bool ContainsIgnoreCase(std::string_view text, std::string_view part) noexcept;
};

} // namespace reality::rhi
