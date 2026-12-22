#include <RealityCore/NodeGraph/CodeNumber.h>

#include <RealityCore/Assert/Assert.h>

#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <string_view>

namespace reality::core
{
namespace
{

// std::to_chars gives the shortest digits; the layout is chosen here, so that it does not depend on the choice
// that each standard library makes between fixed and scientific notation.
template <class Number>
std::string FormatShortest(Number value)
{
    REALITY_ASSERT_MSG(std::isfinite(value), "A number of source code must be finite");
    std::array<char, 32> buffer; // Enough for the shortest scientific form of any double.
    const auto result =
        std::to_chars(buffer.data(), buffer.data() + buffer.size(), value, std::chars_format::scientific);
    const std::string_view scientific(buffer.data(), static_cast<std::size_t>(result.ptr - buffer.data()));

    const std::size_t exponentAt = scientific.find('e');
    if (exponentAt == std::string_view::npos)
    {
        return std::string(scientific); // Not finite.
    }
    const bool isNegative = scientific.front() == '-';
    std::string digits;
    for (const char character : scientific.substr(0, exponentAt))
    {
        if (character >= '0' && character <= '9')
        {
            digits.push_back(character);
        }
    }
    int exponent = 0;
    for (const char character : scientific.substr(exponentAt + 2))
    {
        exponent = exponent * 10 + (character - '0');
    }
    exponent = scientific[exponentAt + 1] == '-' ? -exponent : exponent;

    // Fixed notation unless it is longer than the scientific one.
    const int count = static_cast<int>(digits.size());
    const int fixedLength = exponent < 0 ? count + 1 - exponent
                            : exponent >= count - 1 ? exponent + 1
                                                    : count + 1;
    const int scientificLength = static_cast<int>(scientific.size()) - (isNegative ? 1 : 0);
    if (fixedLength > scientificLength)
    {
        return std::string(scientific);
    }

    std::string text = isNegative ? "-" : "";
    if (exponent < 0)
    {
        text += "0." + std::string(static_cast<std::size_t>(-exponent - 1), '0') + digits;
    }
    else
    {
        const auto integerCount = static_cast<std::size_t>(exponent) + 1;
        if (digits.size() <= integerCount)
        {
            text += digits + std::string(integerCount - digits.size(), '0') + ".0";
        }
        else
        {
            text += digits.substr(0, integerCount) + "." + digits.substr(integerCount);
        }
    }
    return text;
}

} // namespace

std::string CodeNumber::Format(float value)
{
    return FormatShortest(value);
}

std::string CodeNumber::Format(double value)
{
    return FormatShortest(value);
}

} // namespace reality::core
