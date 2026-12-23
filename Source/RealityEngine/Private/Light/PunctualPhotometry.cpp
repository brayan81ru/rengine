#include <RealityEngine/Light/PunctualPhotometry.h>

#include <RealityEngine/Light/PointLightComponent.h>
#include <RealityEngine/Light/SpotLightComponent.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace reality::engine
{
namespace
{

float Intensity(float value) noexcept
{
    return std::isfinite(value) && value > 0.0f ? value : 0.0f;
}

float ClampAngle(float degrees, float largest) noexcept
{
    return std::isfinite(degrees)
        ? std::clamp(std::abs(degrees), PunctualPhotometry::kMinSpotAngle, largest)
        : PunctualPhotometry::kMinSpotAngle;
}

} // namespace

float PunctualPhotometry::GetCandelas(const PointLightComponent& light) noexcept
{
    const float intensity = Intensity(light.m_intensity);
    return light.m_unit == LightUnit::Candela ? intensity : intensity / (4.0f * std::numbers::pi_v<float>);
}

float PunctualPhotometry::GetCandelas(const SpotLightComponent& light) noexcept
{
    const float intensity = Intensity(light.m_intensity);
    if (light.m_unit == LightUnit::Candela)
    {
        return intensity;
    }
    if (!light.m_isFocused)
    {
        return intensity / std::numbers::pi_v<float>;
    }
    // 1 - cos(a) as 2 sin^2(a / 2), which does not cancel for a narrow cone.
    const double half = std::sin(0.5 * glm::radians(static_cast<double>(GetOuterAngle(light))));
    return static_cast<float>(intensity / (4.0 * std::numbers::pi * half * half));
}

float PunctualPhotometry::GetOuterAngle(const SpotLightComponent& light) noexcept
{
    return ClampAngle(light.m_outerAngle, kMaxSpotAngle);
}

float PunctualPhotometry::GetInnerAngle(const SpotLightComponent& light) noexcept
{
    return ClampAngle(light.m_innerAngle, GetOuterAngle(light));
}

} // namespace reality::engine
