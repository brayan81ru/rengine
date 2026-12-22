#pragma once

#include <RealityCore/Curves/CurvePoint.h>
#include <RealityCore/Math/Glm.h>

#include <array>
#include <utility>

namespace reality::core
{

// One cubic segment, by its four Bezier control points. Every other kind of cubic converts to it exactly, up to
// rounding, so evaluation, subdivision and drawing are written once.
//
// t is in [0, 1]; it is not clamped, and outside it extrapolates the polynomial. Evaluate(0) and Evaluate(1) are
// exactly the first and last points. Only basic arithmetic and square roots, so that every platform gets the same bits.
//
// A value type. The functions are pure: safe from any thread.
// Source: G. Farin, "Curves and Surfaces for CAGD", 5th edition, chapters 4 to 8.
template <CurvePoint T>
struct CubicBezier
{
    using Scalar = CurveScalar<T>;

    std::array<T, 4> m_points{T(Scalar(0)), T(Scalar(0)), T(Scalar(0)), T(Scalar(0))};

    static CubicBezier FromLine(const T& start, const T& end) noexcept;
    static CubicBezier FromQuadratic(const T& start, const T& control, const T& end) noexcept;

    // The tangents are derivatives with respect to t. For keys separated by a time, multiply them by it first.
    static CubicBezier FromHermite(const T& start, const T& startTangent, const T& end, const T& endTangent) noexcept;

    // The segment from p1 to p2. alpha is the exponent of the distance between points: 0 uniform, 0.5 centripetal,
    // which has neither cusps nor loops, 1 chordal. A power is needed for any other alpha, and its last bits depend on
    // the platform. Points that coincide give no division by zero: an empty interval counts as the one from p1 to p2,
    // and if that one is empty too the segment is the point.
    // Source: C. Yuksel, S. Schaefer, J. Keyser, "Parameterization and applications of Catmull-Rom curves", 2011.
    static CubicBezier FromCatmullRom(const T& p0, const T& p1, const T& p2, const T& p3, Scalar alpha) noexcept;

    // A segment of a uniform cubic B-spline. It does not pass through the points.
    static CubicBezier FromBSpline(const T& p0, const T& p1, const T& p2, const T& p3) noexcept;

    T Evaluate(Scalar t) const noexcept;
    T EvaluateDerivative(Scalar t) const noexcept; // With respect to t.
    T EvaluateSecondDerivative(Scalar t) const noexcept;

    // The parts before and after t, by de Casteljau. The first ends exactly where the second starts.
    std::pair<CubicBezier, CubicBezier> Split(Scalar t) const noexcept;
};

extern template struct CubicBezier<float>;
extern template struct CubicBezier<double>;
extern template struct CubicBezier<glm::vec2>;
extern template struct CubicBezier<glm::vec3>;
extern template struct CubicBezier<glm::vec4>;
extern template struct CubicBezier<glm::dvec3>;

} // namespace reality::core
