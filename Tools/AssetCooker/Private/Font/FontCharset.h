#pragma once

#include <optional>
#include <string_view>
#include <vector>

namespace reality::cooker
{

// The characters that a font is asked for: FontSettings::characters.
class FontCharset
{
public:
    // Strictly increasing. Empty result if the text is not valid, has a surrogate, something above 10FFFF or a range
    // that goes backwards, or has nothing. The ranges may overlap.
    static std::optional<std::vector<char32_t>> Parse(std::string_view text);
};

} // namespace reality::cooker
