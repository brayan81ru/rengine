#include "BackgroundColor.h"

#include <algorithm>
#include <cmath>

namespace reality::sandbox
{

namespace
{

// sRGB electro-optical transfer function, IEC 61966-2-1.
float SrgbToLinear(float value) noexcept
{
    return value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
}

// Alan Ray Smith, "Color Gamut Transform Pairs", SIGGRAPH 1978. offset is 5 for red, 3 for green
// and 1 for blue.
float Channel(float hue, float saturation, float value, float offset) noexcept
{
    float k = std::fmod(offset + hue / 60.0f, 6.0f);
    if (k < 0.0f)
    {
        k += 6.0f;
    }
    return value - value * saturation * std::clamp(std::min(k, 4.0f - k), 0.0f, 1.0f);
}

} // namespace

glm::vec3 BackgroundColor::ToLinear(float hue, float saturation, float value) noexcept
{
    const float s = std::clamp(saturation, 0.0f, 1.0f);
    const float v = std::clamp(value, 0.0f, 1.0f);
    return {SrgbToLinear(Channel(hue, s, v, 5.0f)), SrgbToLinear(Channel(hue, s, v, 3.0f)),
            SrgbToLinear(Channel(hue, s, v, 1.0f))};
}

} // namespace reality::sandbox
