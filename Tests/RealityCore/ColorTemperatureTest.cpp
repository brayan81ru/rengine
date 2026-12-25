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
    const glm::vec3 noon = ColorTemperature::ToLinearSrgb(6500.0f);
    CHECK(noon.r == doctest::Approx(1.0f).epsilon(0.08));
    CHECK(noon.g == doctest::Approx(1.0f).epsilon(0.08));
    CHECK(noon.b == doctest::Approx(1.0f).epsilon(0.08));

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

TEST_CASE("ColorTemperature: estimated back from the color of a lamp, and nothing for another color")
{
    for (const float kelvin : {1000.0f, 1900.0f, 2700.0f, 4100.0f, 6500.0f, 12000.0f, 15000.0f})
    {
        const auto found = ColorTemperature::EstimateKelvin(ColorTemperature::ToLinearSrgb(kelvin) * 0.5f);
        REQUIRE(found.has_value());
        CHECK(*found == doctest::Approx(kelvin).epsilon(0.01));
    }
    CHECK(ColorTemperature::EstimateKelvin(glm::vec3(1.0f)).value_or(0.0f) == doctest::Approx(6500.0f).epsilon(0.1));
    CHECK_FALSE(ColorTemperature::EstimateKelvin({0.0f, 1.0f, 0.0f}).has_value());
    CHECK_FALSE(ColorTemperature::EstimateKelvin({1.0f, 0.0f, 1.0f}).has_value());
    CHECK_FALSE(ColorTemperature::EstimateKelvin(glm::vec3(0.0f)).has_value());
}
