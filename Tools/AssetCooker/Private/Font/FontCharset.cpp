#include <Font/FontCharset.h>

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <system_error>
#include <utility>

namespace reality::cooker
{

namespace
{

constexpr std::uint32_t kLastCodepoint = 0x10FFFF;
constexpr std::uint32_t kFirstSurrogate = 0xD800;
constexpr std::uint32_t kLastSurrogate = 0xDFFF;

std::optional<std::uint32_t> ParseCodepoint(std::string_view text)
{
    std::uint32_t value = 0;
    const char* const end = text.data() + text.size();
    const auto [parsed, error] = std::from_chars(text.data(), end, value, 16);
    if (text.empty() || error != std::errc{} || parsed != end || value > kLastCodepoint)
    {
        return std::nullopt;
    }
    return value;
}

} // namespace

std::optional<std::vector<char32_t>> FontCharset::Parse(std::string_view text)
{
    std::vector<std::pair<std::uint32_t, std::uint32_t>> ranges;
    for (std::size_t start = 0; start <= text.size();)
    {
        const std::size_t comma = std::min(text.find(',', start), text.size());
        const std::string_view token = text.substr(start, comma - start);
        const std::size_t dash = token.find('-');
        const auto first = ParseCodepoint(token.substr(0, dash));
        const auto last = dash == std::string_view::npos ? first : ParseCodepoint(token.substr(dash + 1));
        if (!first || !last || *last < *first || (*first <= kLastSurrogate && *last >= kFirstSurrogate))
        {
            return std::nullopt;
        }
        ranges.emplace_back(*first, *last);
        start = comma + 1;
    }

    // Sorted and without overlaps, so a long list of long ranges costs no more than its characters.
    std::sort(ranges.begin(), ranges.end());
    std::vector<char32_t> characters;
    std::uint32_t next = 0;
    for (const auto& [first, last] : ranges)
    {
        for (std::uint32_t codepoint = std::max(first, next); codepoint <= last; ++codepoint)
        {
            characters.push_back(static_cast<char32_t>(codepoint));
        }
        next = std::max(next, last + 1);
    }
    return characters;
}

} // namespace reality::cooker
