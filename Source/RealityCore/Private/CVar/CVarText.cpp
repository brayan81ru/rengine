#include <RealityCore/CVar/CVarText.h>

#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <system_error>

#if !defined(__cpp_lib_to_chars)
#include <locale>
#include <sstream>
#endif

namespace reality::core
{
namespace
{

template <class Number>
std::string FormatNumber(Number value)
{
    std::array<char, 32> buffer; // Enough for any int32 and any shortest float.
    const auto result = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
    return std::string(buffer.data(), result.ptr);
}

template <class Number>
std::optional<Number> FromChars(std::string_view text)
{
    Number value{};
    const char* end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end)
    {
        return std::nullopt;
    }
    return value;
}

#if defined(__cpp_lib_to_chars)

std::optional<float> ParseFloat(std::string_view text)
{
    const std::optional<float> value = FromChars<float>(text);
    return value && std::isfinite(*value) ? value : std::nullopt;
}

#else

// Standard libraries without std::from_chars for float (libc++, so Apple Clang): a stream with the
// classic locale. The syntax is checked first, because streams accept more than from_chars.
bool IsDecimalNumber(std::string_view text)
{
    std::size_t i = 0;
    const auto skipDigits = [&] {
        const std::size_t start = i;
        while (i < text.size() && text[i] >= '0' && text[i] <= '9')
        {
            ++i;
        }
        return i - start;
    };
    const auto skip = [&](char a, char b) {
        const bool isMatch = i < text.size() && (text[i] == a || text[i] == b);
        i += isMatch ? 1 : 0;
        return isMatch;
    };

    skip('-', '-');
    std::size_t digits = skipDigits();
    if (skip('.', '.'))
    {
        digits += skipDigits();
    }
    if (digits == 0)
    {
        return false;
    }
    if (skip('e', 'E'))
    {
        skip('+', '-');
        if (skipDigits() == 0)
        {
            return false;
        }
    }
    return i == text.size();
}

std::optional<float> ParseFloat(std::string_view text)
{
    if (!IsDecimalNumber(text))
    {
        return std::nullopt;
    }
    std::istringstream stream{std::string(text)};
    stream.imbue(std::locale::classic());
    float value = 0.0f;
    stream >> value;
    // Some libraries report a correctly parsed subnormal as a failure.
    const bool isSubnormal = value != 0.0f && std::abs(value) < std::numeric_limits<float>::min();
    if ((stream.fail() && !isSubnormal) || !std::isfinite(value))
    {
        return std::nullopt;
    }
    return value;
}

#endif

template <class T>
std::optional<CVarValue> ToValue(const std::optional<T>& value)
{
    if (!value)
    {
        return std::nullopt;
    }
    return CVarValue(std::in_place_type<T>, *value);
}

} // namespace

std::string CVarText::Format(const CVarValue& value)
{
    switch (static_cast<CVarType>(value.index()))
    {
    case CVarType::Bool:
        return std::get<bool>(value) ? "true" : "false";
    case CVarType::Int:
        return FormatNumber(std::get<std::int32_t>(value));
    case CVarType::Float:
        return FormatNumber(std::get<float>(value));
    case CVarType::String:
        return std::get<std::string>(value);
    }
    return {};
}

std::optional<CVarValue> CVarText::Parse(CVarType type, std::string_view text)
{
    switch (type)
    {
    case CVarType::Bool:
        if (text == "true" || text == "1")
        {
            return CVarValue(std::in_place_type<bool>, true);
        }
        if (text == "false" || text == "0")
        {
            return CVarValue(std::in_place_type<bool>, false);
        }
        return std::nullopt;
    case CVarType::Int:
        return ToValue(FromChars<std::int32_t>(text));
    case CVarType::Float:
        return ToValue(ParseFloat(text));
    case CVarType::String:
        return CVarValue(std::in_place_type<std::string>, text);
    }
    return std::nullopt;
}

} // namespace reality::core
