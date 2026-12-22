#include <RealityCore/Tween/EasingFunctions.h>

#include <cmath>
#include <numbers>

namespace reality::core
{
namespace
{

// Constants of https://easings.net/.
constexpr double kBackOvershoot = 1.70158;
constexpr double kBackInOutOvershoot = kBackOvershoot * 1.525;
constexpr double kElasticPeriod = 2.0 * std::numbers::pi / 3.0;
constexpr double kElasticInOutPeriod = 2.0 * std::numbers::pi / 4.5;
constexpr double kBounceStrength = 7.5625;
constexpr double kBounceSpan = 2.75;

// Repeated products, so that every platform gets the same bits.
double Power(double value, int exponent) noexcept
{
    double result = value;
    for (int i = 1; i < exponent; ++i)
    {
        result *= value;
    }
    return result;
}

// Every family is defined by its In curve: Out is it turned around, and InOut is half of each.
template <class In>
double Out(In in, double t) noexcept
{
    return 1.0 - in(1.0 - t);
}

template <class In>
double InOut(In in, double t) noexcept
{
    return t < 0.5 ? in(2.0 * t) * 0.5 : 1.0 - in(2.0 - 2.0 * t) * 0.5;
}

double QuadIn(double t) noexcept
{
    return Power(t, 2);
}

double CubicIn(double t) noexcept
{
    return Power(t, 3);
}

double QuartIn(double t) noexcept
{
    return Power(t, 4);
}

double QuintIn(double t) noexcept
{
    return Power(t, 5);
}

double SineIn(double t) noexcept
{
    return 1.0 - std::cos(t * std::numbers::pi * 0.5);
}

double ExpoIn(double t) noexcept
{
    return t <= 0.0 ? 0.0 : std::pow(2.0, 10.0 * t - 10.0);
}

double CircIn(double t) noexcept
{
    return 1.0 - std::sqrt(1.0 - t * t);
}

double BackCurve(double t, double overshoot) noexcept
{
    return t * t * ((overshoot + 1.0) * t - overshoot);
}

double BackIn(double t) noexcept
{
    return BackCurve(t, kBackOvershoot);
}

// The limits are special cases: the decaying sine does not reach them.
double ElasticIn(double t) noexcept
{
    if (t <= 0.0 || t >= 1.0)
    {
        return t <= 0.0 ? 0.0 : 1.0;
    }
    return -std::pow(2.0, 10.0 * t - 10.0) * std::sin((10.0 * t - 10.75) * kElasticPeriod);
}

double ElasticInOut(double t) noexcept
{
    const double wave = std::sin((20.0 * t - 11.125) * kElasticInOutPeriod);
    return t < 0.5 ? -std::pow(2.0, 20.0 * t - 10.0) * wave * 0.5
                   : std::pow(2.0, 10.0 - 20.0 * t) * wave * 0.5 + 1.0;
}

// Four arcs of parabola.
double BounceOut(double t) noexcept
{
    if (t < 1.0 / kBounceSpan)
    {
        return kBounceStrength * t * t;
    }
    if (t < 2.0 / kBounceSpan)
    {
        const double at = t - 1.5 / kBounceSpan;
        return kBounceStrength * at * at + 0.75;
    }
    if (t < 2.5 / kBounceSpan)
    {
        const double at = t - 2.25 / kBounceSpan;
        return kBounceStrength * at * at + 0.9375;
    }
    const double at = t - 2.625 / kBounceSpan;
    return kBounceStrength * at * at + 0.984375;
}

double BounceIn(double t) noexcept
{
    return 1.0 - BounceOut(1.0 - t);
}

} // namespace

double EasingFunctions::Evaluate(Easing easing, double time) noexcept
{
    if (!(time > 0.0))
    {
        return 0.0;
    }
    if (time >= 1.0)
    {
        return 1.0;
    }

    const double t = time;
    switch (easing)
    {
    case Easing::Linear: return t;
    case Easing::QuadIn: return QuadIn(t);
    case Easing::QuadOut: return Out(QuadIn, t);
    case Easing::QuadInOut: return InOut(QuadIn, t);
    case Easing::CubicIn: return CubicIn(t);
    case Easing::CubicOut: return Out(CubicIn, t);
    case Easing::CubicInOut: return InOut(CubicIn, t);
    case Easing::QuartIn: return QuartIn(t);
    case Easing::QuartOut: return Out(QuartIn, t);
    case Easing::QuartInOut: return InOut(QuartIn, t);
    case Easing::QuintIn: return QuintIn(t);
    case Easing::QuintOut: return Out(QuintIn, t);
    case Easing::QuintInOut: return InOut(QuintIn, t);
    case Easing::SineIn: return SineIn(t);
    case Easing::SineOut: return Out(SineIn, t);
    case Easing::SineInOut: return InOut(SineIn, t);
    case Easing::ExpoIn: return ExpoIn(t);
    case Easing::ExpoOut: return Out(ExpoIn, t);
    case Easing::ExpoInOut: return InOut(ExpoIn, t);
    case Easing::CircIn: return CircIn(t);
    case Easing::CircOut: return Out(CircIn, t);
    case Easing::CircInOut: return InOut(CircIn, t);
    case Easing::BackIn: return BackIn(t);
    case Easing::BackOut: return Out(BackIn, t);
    case Easing::BackInOut:
        // Its own overshoot, not that of BackIn.
        return InOut([](double at) { return BackCurve(at, kBackInOutOvershoot); }, t);
    case Easing::ElasticIn: return ElasticIn(t);
    case Easing::ElasticOut: return Out(ElasticIn, t);
    case Easing::ElasticInOut: return ElasticInOut(t);
    case Easing::BounceIn: return BounceIn(t);
    case Easing::BounceOut: return BounceOut(t);
    case Easing::BounceInOut: return InOut(BounceIn, t);
    }
    return t;
}

} // namespace reality::core
