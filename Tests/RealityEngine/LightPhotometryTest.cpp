#include <RealityEngine/Light/LightPresets.h>
#include <RealityEngine/Light/PunctualPhotometry.h>

#include <doctest/doctest.h>

#include <cmath>
#include <limits>
#include <numbers>

using namespace reality::engine;

namespace
{

constexpr double kPi = std::numbers::pi;

// Lumens that go through the sphere around the light: the integral of its intensity, without the soft edge of the cone.
double IntegrateFlux(double candelas, double halfAngle)
{
    constexpr int kSteps = 20000;
    double flux = 0.0;
    for (int i = 0; i < kSteps; ++i)
    {
        const double angle = (i + 0.5) * halfAngle / kSteps;
        flux += candelas * 2.0 * kPi * std::sin(angle) * halfAngle / kSteps;
    }
    return flux;
}

} // namespace

TEST_CASE("PunctualPhotometry: the lumens of a light go out of it")
{
    PointLightComponent point;
    point.m_intensity = 800.0f;
    CHECK(PunctualPhotometry::GetCandelas(point) == doctest::Approx(800.0 / (4.0 * kPi)));
    CHECK(IntegrateFlux(PunctualPhotometry::GetCandelas(point), kPi) == doctest::Approx(800.0));

    SpotLightComponent spot;
    spot.m_intensity = 800.0f;
    for (const float outer : {0.5f, 5.0f, 45.0f, 90.0f})
    {
        CAPTURE(outer);
        spot.m_outerAngle = outer;
        CHECK(IntegrateFlux(PunctualPhotometry::GetCandelas(spot), outer * kPi / 180.0) == doctest::Approx(800.0));
    }
    // The candelas of a spot that is not focused do not depend on its cone.
    spot.m_isFocused = false;
    for (const float outer : {10.0f, 80.0f})
    {
        spot.m_outerAngle = outer;
        CHECK(PunctualPhotometry::GetCandelas(spot) == doctest::Approx(800.0 / kPi));
    }
}

TEST_CASE("PunctualPhotometry: candelas as they are, and nothing for what is not valid")
{
    PointLightComponent point;
    SpotLightComponent spot;
    point.m_unit = spot.m_unit = LightUnit::Candela;
    point.m_intensity = spot.m_intensity = 25.0f;
    CHECK(PunctualPhotometry::GetCandelas(point) == 25.0f);
    CHECK(PunctualPhotometry::GetCandelas(spot) == 25.0f);
    for (const float value : {-1.0f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()})
    {
        point.m_intensity = spot.m_intensity = value;
        CHECK(PunctualPhotometry::GetCandelas(point) == 0.0f);
        CHECK(PunctualPhotometry::GetCandelas(spot) == 0.0f);
    }
}

TEST_CASE("PunctualPhotometry: the cone is clamped as in Filament")
{
    SpotLightComponent spot;
    CHECK(PunctualPhotometry::GetOuterAngle(spot) == 45.0f);
    CHECK(PunctualPhotometry::GetInnerAngle(spot) == 33.75f);
    spot.m_outerAngle = 120.0f;
    spot.m_innerAngle = -10.0f;
    CHECK(PunctualPhotometry::GetOuterAngle(spot) == 90.0f);
    CHECK(PunctualPhotometry::GetInnerAngle(spot) == 10.0f);
    spot.m_outerAngle = std::numeric_limits<float>::quiet_NaN();
    CHECK(PunctualPhotometry::GetOuterAngle(spot) == PunctualPhotometry::kMinSpotAngle);
    CHECK(PunctualPhotometry::GetInnerAngle(spot) == PunctualPhotometry::kMinSpotAngle);
}

TEST_CASE("LightPresets: lamps of real values")
{
    CHECK(PunctualPhotometry::GetCandelas(LightPresets::Make(PointLightPreset::Candle)) == doctest::Approx(1.0));
    CHECK(LightPresets::Make(PointLightPreset::Bulb40W).m_intensity == 450.0f);
    CHECK(LightPresets::Make(PointLightPreset::Bulb60W).m_intensity == 800.0f);
    CHECK(LightPresets::Make(PointLightPreset::Bulb100W).m_intensity == 1600.0f);
    for (const PointLightPreset preset : {PointLightPreset::Candle, PointLightPreset::Bulb40W,
                                          PointLightPreset::Bulb60W, PointLightPreset::Bulb100W})
    {
        const PointLightComponent light = LightPresets::Make(preset);
        CHECK(light.m_unit == LightUnit::Lumen);
        CHECK(light.m_range > 0.0f);
        CHECK(light.m_sourceRadius > 0.0f);
        CHECK(light.m_color.r == 1.0f); // All of them are warm.
        CHECK(light.m_color.b < light.m_color.g);
    }
    for (const SpotLightPreset preset : {SpotLightPreset::Flashlight, SpotLightPreset::Downlight,
                                         SpotLightPreset::StreetLamp, SpotLightPreset::CarHeadlight})
    {
        const SpotLightComponent light = LightPresets::Make(preset);
        CHECK(light.m_intensity > 0.0f);
        CHECK(light.m_range > 0.0f);
        CHECK(light.m_sourceRadius > 0.0f);
        CHECK(light.m_innerAngle < light.m_outerAngle);
        CHECK(light.m_outerAngle <= PunctualPhotometry::kMaxSpotAngle);
    }
    const DirectionalLightComponent sun = LightPresets::Make(DirectionalLightPreset::Sun);
    CHECK(sun.m_illuminance == 100000.0f);
    CHECK(sun.m_angularRadius == DirectionalLightComponent{}.m_angularRadius);
    const DirectionalLightComponent moon = LightPresets::Make(DirectionalLightPreset::Moon);
    CHECK(moon.m_illuminance == 1.0f);
    CHECK(moon.m_angularRadius >= DirectionalLightComponent::kMinAngularRadius);
}
