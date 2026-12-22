#include <RealityCore/Tween/EasingFunctions.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

using namespace reality::core;

namespace
{

constexpr int kEasingCount = 31;

double Value(Easing easing, double time)
{
    return EasingFunctions::Evaluate(easing, time);
}

} // namespace

TEST_CASE("EasingFunctions: the 31 go exactly from 0 to 1 and are continuous")
{
    for (int i = 0; i < kEasingCount; ++i)
    {
        CAPTURE(i);
        const auto easing = static_cast<Easing>(i);
        CHECK(Value(easing, 0.0) == 0.0);
        CHECK(Value(easing, 1.0) == 1.0);
        CHECK(Value(easing, -2.0) == 0.0);
        CHECK(Value(easing, 2.0) == 1.0);
        CHECK(Value(easing, std::numeric_limits<double>::quiet_NaN()) == 0.0);

        double previous = 0.0;
        double largestStep = 0.0;
        for (int step = 1; step <= 100000; ++step)
        {
            const double value = Value(easing, step / 100000.0);
            largestStep = std::max(largestStep, std::abs(value - previous));
            previous = value;
        }
        // Circ has a vertical tangent at one end; the others are much flatter.
        CHECK(largestStep < 0.01);
    }
}

TEST_CASE("EasingFunctions: Out mirrors In, and InOut is symmetric")
{
    for (int first = 1; first + 2 < kEasingCount; first += 3)
    {
        CAPTURE(first);
        for (int step = 1; step < 20; ++step)
        {
            const double t = step / 20.0;
            const auto in = static_cast<Easing>(first);
            const auto out = static_cast<Easing>(first + 1);
            const auto inOut = static_cast<Easing>(first + 2);
            CHECK(Value(out, t) == doctest::Approx(1.0 - Value(in, 1.0 - t)));
            CHECK(Value(inOut, t) + Value(inOut, 1.0 - t) == doctest::Approx(1.0));
        }
    }
}

TEST_CASE("EasingFunctions: values of the definitions")
{
    CHECK(Value(Easing::Linear, 0.3) == 0.3);
    CHECK(Value(Easing::QuadIn, 0.5) == 0.25);
    CHECK(Value(Easing::QuadInOut, 0.25) == 0.125);
    CHECK(Value(Easing::CubicOut, 0.5) == 0.875);
    CHECK(Value(Easing::QuartIn, 0.5) == 0.0625);
    CHECK(Value(Easing::QuintInOut, 0.25) == 0.015625);
    CHECK(Value(Easing::SineIn, 0.5) == doctest::Approx(1.0 - std::numbers::sqrt2 / 2.0));
    CHECK(Value(Easing::SineInOut, 0.25) == doctest::Approx(0.5 - std::numbers::sqrt2 / 4.0));
    CHECK(Value(Easing::ExpoIn, 0.5) == doctest::Approx(0.03125));
    CHECK(Value(Easing::ExpoOut, 0.5) == doctest::Approx(0.96875));
    CHECK(Value(Easing::CircIn, 0.6) == doctest::Approx(0.2));
    CHECK(Value(Easing::BackIn, 0.5) == doctest::Approx(-0.0876975));
    CHECK(Value(Easing::BackInOut, 0.25) == doctest::Approx(-0.09968184));
    CHECK(Value(Easing::ElasticIn, 0.5) == doctest::Approx(-0.015625));
    CHECK(Value(Easing::ElasticOut, 0.5) == doctest::Approx(1.015625));
    CHECK(Value(Easing::ElasticInOut, 0.25) == doctest::Approx(0.01196944));
    CHECK(Value(Easing::BounceOut, 0.5) == doctest::Approx(0.765625));
    CHECK(Value(Easing::BounceIn, 0.5) == doctest::Approx(0.234375));
    CHECK(Value(static_cast<Easing>(200), 0.3) == 0.3);
}
