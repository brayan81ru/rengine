#pragma once

#include <string_view>

namespace reality::core
{

class Utf8
{
public:
    // Well-formed per RFC 3629: no overlong forms, surrogates or values above U+10FFFF.
    static bool IsValid(std::string_view text) noexcept;
};

} // namespace reality::core
