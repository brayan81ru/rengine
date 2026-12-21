#pragma once

#include <cstddef>
#include <string_view>

namespace reality::core
{

class Utf8
{
public:
    // Well-formed per RFC 3629: no overlong forms, surrogates or values above U+10FFFF.
    static bool IsValid(std::string_view text) noexcept;

    // Length of text without a trailing, incomplete multi-byte sequence, as left by cutting a
    // valid UTF-8 string at an arbitrary byte.
    static std::size_t CompletePrefixLength(std::string_view text) noexcept;
};

} // namespace reality::core
