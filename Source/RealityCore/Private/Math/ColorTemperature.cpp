#include <RealityCore/Math/ColorTemperature.h>

#include <algorithm>
#include <cmath>

namespace reality::core
{

// Adapted from Google Filament v1.82.0, filament/src/Color.cpp, Color::cct. Copyright (C) The Android Open Source
// Project, Apache License 2.0 (http://www.apache.org/licenses/LICENSE-2.0). See third_party/NOTICES.md.
// The Planckian locus is the approximation of Krystek, "An algorithm to calculate correlated colour temperature", 1985.
glm::vec3 ColorTemperature::ToLinearSrgb(float kelvin) noexcept
{
    const float k = std::isfinite(kelvin) ? std::clamp(kelvin, kMinKelvin, kMaxKelvin) : kMinKelvin;
    const float k2 = k * k;
    // CIE 1960 UCS.
    const float u = (0.860117757f + 1.54118254e-4f * k + 1.28641212e-7f * k2)
        / (1.0f + 8.42420235e-4f * k + 7.08145163e-7f * k2);
    const float v = (0.317398726f + 4.22806245e-5f * k + 4.20481691e-8f * k2)
        / (1.0f - 2.89741816e-5f * k + 1.61456053e-7f * k2);
    const float d = 1.0f / (2.0f * u - 8.0f * v + 4.0f);
    const float x = 3.0f * u * d;
    const float y = 2.0f * v * d;
    // XYZ with a luminance of 1, and then the matrix of sRGB with its white D65 (IEC 61966-2-1).
    const glm::vec3 xyz(x / y, 1.0f, (1.0f - x - y) / y);
    const glm::vec3 linear(glm::dot(xyz, glm::vec3(3.2404542f, -1.5371385f, -0.4985314f)),
                           glm::dot(xyz, glm::vec3(-0.9692660f, 1.8760108f, 0.0415560f)),
                           glm::dot(xyz, glm::vec3(0.0556434f, -0.2040259f, 1.0572252f)));
    const float largest = std::max({1.0e-5f, linear.r, linear.g, linear.b});
    return glm::clamp(linear / largest, glm::vec3(0.0f), glm::vec3(1.0f));
}

} // namespace reality::core
