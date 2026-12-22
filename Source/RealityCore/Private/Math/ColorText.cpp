#include <RealityCore/Math/ColorText.h>

#include <cmath>
#include <cstddef>

namespace reality::core
{
namespace
{

// -1 if it is not a hexadecimal digit.
int HexDigit(char character) noexcept
{
    if (character >= '0' && character <= '9')
    {
        return character - '0';
    }
    if (character >= 'a' && character <= 'f')
    {
        return character - 'a' + 10;
    }
    if (character >= 'A' && character <= 'F')
    {
        return character - 'A' + 10;
    }
    return -1;
}

// sRGB electro-optical transfer function, IEC 61966-2-1.
float ToLinear(float value) noexcept
{
    return value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
}

} // namespace

std::optional<glm::vec4> ColorText::Parse(std::string_view text) noexcept
{
    if (text.starts_with('#'))
    {
        text.remove_prefix(1);
    }
    if (text.size() != 6 && text.size() != 8)
    {
        return std::nullopt;
    }
    glm::vec4 color(1.0f);
    for (std::size_t i = 0; i < text.size() / 2; ++i)
    {
        const int high = HexDigit(text[i * 2]);
        const int low = HexDigit(text[i * 2 + 1]);
        if (high < 0 || low < 0)
        {
            return std::nullopt;
        }
        const float value = static_cast<float>(high * 16 + low) / 255.0f;
        color[static_cast<glm::length_t>(i)] = i < 3 ? ToLinear(value) : value;
    }
    return color;
}

} // namespace reality::core
