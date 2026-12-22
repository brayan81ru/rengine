#include <RealityCore/Math/Exposure.h>

#include <doctest/doctest.h>

using reality::core::Exposure;

TEST_CASE("Exposure: the reference values of Filament")
{
    const float sunny = Exposure::ComputeEv100(16.0f, 1.0f / 125.0f, 100.0f);
    CHECK(sunny == doctest::Approx(14.9658f).epsilon(1.0e-5));
    CHECK(Exposure::ToExposure(sunny) == doctest::Approx(2.6042e-5f).epsilon(1.0e-4));
    CHECK(Exposure::ToLuminance(sunny) == doctest::Approx(4000.0f).epsilon(1.0e-5));
    CHECK(Exposure::ToIlluminance(sunny) == doctest::Approx(80000.0f).epsilon(1.0e-5));

    CHECK(Exposure::ComputeEv100(1.0f, 1.0f, 100.0f) == 0.0f);
    CHECK(Exposure::ToExposure(0.0f) == doctest::Approx(1.0f / 1.2f));
    CHECK(Exposure::ToLuminance(0.0f) == doctest::Approx(0.125f));
    CHECK(Exposure::ToIlluminance(0.0f) == doctest::Approx(2.5f));
    // Twice the sensitivity is one stop less.
    CHECK(Exposure::ComputeEv100(1.0f, 1.0f, 200.0f) == doctest::Approx(-1.0f));
}

TEST_CASE("Exposure: luminance and illuminance are the inverses")
{
    for (float ev100 = -6.0f; ev100 <= 20.0f; ev100 += 1.3f)
    {
        CHECK(Exposure::Ev100FromLuminance(Exposure::ToLuminance(ev100)) == doctest::Approx(ev100).epsilon(1.0e-5));
        CHECK(Exposure::Ev100FromIlluminance(Exposure::ToIlluminance(ev100)) == doctest::Approx(ev100).epsilon(1.0e-5));
    }
}
