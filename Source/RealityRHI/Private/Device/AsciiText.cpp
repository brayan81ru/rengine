#include "Device/AsciiText.h"

#include <algorithm>

namespace reality::rhi
{

namespace
{

constexpr char ToLower(char c) noexcept
{
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

bool SameLetter(char a, char b) noexcept
{
    return ToLower(a) == ToLower(b);
}

} // namespace

bool AsciiText::EqualsIgnoreCase(std::string_view a, std::string_view b) noexcept
{
    return std::ranges::equal(a, b, &SameLetter);
}

bool AsciiText::ContainsIgnoreCase(std::string_view text, std::string_view part) noexcept
{
    return part.empty() || !std::ranges::search(text, part, &SameLetter).empty();
}

} // namespace reality::rhi
