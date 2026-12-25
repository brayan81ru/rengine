#pragma once

#include <RealityCore/Math/Glm.h>

#include <optional>

namespace reality::core
{

// The color of a light by its correlated color temperature. Safe from any thread.
class ColorTemperature
{
public:
    static constexpr float kMinKelvin = 1000.0f;
    static constexpr float kMaxKelvin = 15000.0f;

    ColorTemperature() = delete;

    // Linear, with the primaries of sRGB, and its largest component 1. kelvin: clamped to the limits above; what is not
    // finite counts as the minimum.
    static glm::vec3 ToLinearSrgb(float kelvin) noexcept;

    // The temperature whose color is color, whatever its brightness: the inverse of ToLinearSrgb. Empty if it is not the
    // color of a lamp, such as green, or has no light. White is close to 6500 K.
    static std::optional<float> EstimateKelvin(const glm::vec3& color) noexcept;
};

} // namespace reality::core
