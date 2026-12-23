#include "SandboxLights.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityRenderer/Scene/PunctualLightProxy.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace reality::sandbox
{

namespace
{

core::CVar<std::int32_t> CVarCount("sys.Sandbox.Lights.Count", 256, "Point and spot lights of the scene, [0, 1024].");
core::CVar<float> CVarIntensity("sys.Sandbox.Lights.Intensity", 16.0f,
                                "Intensity of a point light of the scene, candela. A spot has eight times more.");
core::CVar<float> CVarRange("sys.Sandbox.Lights.Range", 2.0f,
                            "Range of a point light of the scene, meters. A spot reaches three times farther.");
core::CVar<float> CVarSpeed("sys.Sandbox.Lights.Speed", 1.0f, "Speed of the lights of the scene.");

constexpr std::int32_t kMaxCount = 1024;
constexpr double kFloorSize = 22.0; // Meters of the side of the square that they fill.
constexpr double kSpotHeight = 4.0;
constexpr float kSpotIntensity = 8.0f;
constexpr float kSpotRange = 3.0f;
constexpr float kSpotOuterAngle = 0.45f; // Radians.
constexpr float kSpotInnerAngle = 0.2f;

double Fraction(double value) noexcept
{
    return value - std::floor(value);
}

// A color with one component of 1 and another of 0.1, of a hue in [0, 1).
glm::vec3 GetColor(double hue) noexcept
{
    const auto channel = [hue](double offset) {
        return static_cast<float>(std::clamp(std::abs(Fraction(hue + offset) * 6.0 - 3.0) - 1.0, 0.1, 1.0));
    };
    return {channel(0.0), channel(2.0 / 3.0), channel(1.0 / 3.0)};
}

} // namespace

void SandboxLights::Update(float seconds)
{
    m_time += static_cast<double>(seconds) * static_cast<double>(CVarSpeed.Get());
}

void SandboxLights::CopyTo(std::vector<renderer::PunctualLightProxy>& lights) const
{
    const std::int32_t count = std::clamp(CVarCount.Get(), 0, kMaxCount);
    for (std::int32_t i = 0; i < count; ++i)
    {
        // Places that fill the square evenly with any count.
        // Source: Roberts, "The Unreasonable Effectiveness of Quasirandom Sequences", 2018, the sequence R2.
        const double x = Fraction(0.5 + i * 0.7548776662466927);
        const double z = Fraction(0.5 + i * 0.5698402909980532);
        const double random = Fraction(i * std::numbers::phi);
        // Most of them near the floor.
        const double height = 0.3 + 4.5 * std::pow(Fraction(i * std::numbers::sqrt2), 2.0);
        const double angle = 2.0 * std::numbers::pi * random + m_time * (0.4 + 0.6 * random) * (i % 2 == 0 ? 1.0 : -1.0);
        const double radius = 0.4 + 0.8 * random;

        renderer::PunctualLightProxy& light = lights.emplace_back();
        light.position = {(x - 0.5) * kFloorSize + std::cos(angle) * radius, height,
                          (z - 0.5) * kFloorSize + std::sin(angle) * radius};
        light.color = GetColor(random);
        light.intensity = std::max(CVarIntensity.Get(), 0.0f);
        light.range = std::max(CVarRange.Get(), 0.0f);
        if (i % 4 == 3)
        {
            light.type = renderer::PunctualLightType::Spot;
            light.position.y = kSpotHeight;
            light.direction = glm::vec3(0.0f, -1.0f, 0.0f);
            light.intensity *= kSpotIntensity;
            light.range *= kSpotRange;
            light.innerAngle = kSpotInnerAngle;
            light.outerAngle = kSpotOuterAngle;
        }
    }
}

} // namespace reality::sandbox
