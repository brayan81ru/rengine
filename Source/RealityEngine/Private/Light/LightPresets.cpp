#include <RealityEngine/Light/LightPresets.h>

#include <RealityCore/Math/ColorTemperature.h>

#include <numbers>

namespace reality::engine
{
namespace
{

PointLightComponent MakePoint(float lumens, float kelvin, float range, float sourceRadius) noexcept
{
    return {.m_color = core::ColorTemperature::ToLinearSrgb(kelvin),
            .m_intensity = lumens,
            .m_range = range,
            .m_sourceRadius = sourceRadius};
}

SpotLightComponent MakeSpot(float lumens, float kelvin, float range, float sourceRadius, float innerAngle,
                            float outerAngle) noexcept
{
    return {.m_color = core::ColorTemperature::ToLinearSrgb(kelvin),
            .m_intensity = lumens,
            .m_range = range,
            .m_sourceRadius = sourceRadius,
            .m_innerAngle = innerAngle,
            .m_outerAngle = outerAngle};
}

} // namespace

PointLightComponent LightPresets::Make(PointLightPreset preset) noexcept
{
    switch (preset)
    {
    case PointLightPreset::Candle:
        return MakePoint(4.0f * std::numbers::pi_v<float>, 1900.0f, 5.0f, 0.01f);
    case PointLightPreset::Bulb40W:
        return MakePoint(450.0f, 2700.0f, 8.0f, 0.03f);
    case PointLightPreset::Bulb60W:
        return MakePoint(800.0f, 2700.0f, 10.0f, 0.03f);
    case PointLightPreset::Bulb100W:
        return MakePoint(1600.0f, 2700.0f, 14.0f, 0.03f);
    }
    return {};
}

SpotLightComponent LightPresets::Make(SpotLightPreset preset) noexcept
{
    switch (preset)
    {
    case SpotLightPreset::Flashlight:
        return MakeSpot(300.0f, 6000.0f, 30.0f, 0.02f, 6.0f, 15.0f);
    case SpotLightPreset::Downlight:
        return MakeSpot(800.0f, 3000.0f, 8.0f, 0.04f, 20.0f, 45.0f);
    case SpotLightPreset::StreetLamp:
        return MakeSpot(10000.0f, 4000.0f, 30.0f, 0.1f, 40.0f, 70.0f);
    case SpotLightPreset::CarHeadlight:
        return MakeSpot(1000.0f, 3200.0f, 50.0f, 0.03f, 8.0f, 25.0f);
    }
    return {};
}

DirectionalLightComponent LightPresets::Make(DirectionalLightPreset preset) noexcept
{
    DirectionalLightComponent light; // The defaults are those of the Sun.
    if (preset == DirectionalLightPreset::Moon)
    {
        light.m_color = core::ColorTemperature::ToLinearSrgb(4100.0f);
        light.m_illuminance = 1.0f;
        light.m_angularRadius = 0.259f; // Half of the 31 arc minutes of its mean apparent diameter.
    }
    return light;
}

} // namespace reality::engine
