#include <RealityCore/Math/ColorTemperature.h>

#include <doctest/doctest.h>

#include <limits>

using reality::core::ColorTemperature;

TEST_CASE("ColorTemperature: from the orange of a flame to the blue of the sky")
{
    const glm::vec3 candle = ColorTemperature::ToLinearSrgb(1900.0f);
    CHECK(candle.r == 1.0f);
    CHECK(candle.g < 0.4f);
    CHECK(candle.b < 0.05f);

    // Near the white of sRGB, D65, which is a little off the Planckian locus.
    const glm::vec3 daylight = ColorTemperature::ToLinearSrgb(6500.0f);
    CHECK(daylight.r == doctest::Approx(1.0f).epsilon(0.08));
    CHECK(daylight.g == doctest::Approx(1.0f).epsilon(0.08));
    CHECK(daylight.b == doctest::Approx(1.0f).epsilon(0.08));

    const glm::vec3 sky = ColorTemperature::ToLinearSrgb(12000.0f);
    CHECK(sky.b == 1.0f);
    CHECK(sky.r < sky.g);

    // Warmer lights have less blue.
    CHECK(ColorTemperature::ToLinearSrgb(2700.0f).b < ColorTemperature::ToLinearSrgb(4000.0f).b);
}

TEST_CASE("ColorTemperature: clamped")
{
    CHECK(ColorTemperature::ToLinearSrgb(0.0f) == ColorTemperature::ToLinearSrgb(ColorTemperature::kMinKelvin));
    CHECK(ColorTemperature::ToLinearSrgb(1.0e9f) == ColorTemperature::ToLinearSrgb(ColorTemperature::kMaxKelvin));
    CHECK(ColorTemperature::ToLinearSrgb(std::numeric_limits<float>::quiet_NaN())
          == ColorTemperature::ToLinearSrgb(ColorTemperature::kMinKelvin));
}
