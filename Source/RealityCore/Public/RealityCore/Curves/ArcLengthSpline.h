#pragma once

#include <RealityCore/Curves/CurvePoint.h>
#include <RealityCore/Curves/Spline.h>
#include <RealityCore/Math/Glm.h>

#include <vector>

namespace reality::core
{

// A spline measured along its length, to move at constant speed or place things at equal distances.
//
// The length is the integral of the speed by Gauss-Legendre quadrature, adaptive in each segment. The table keeps the
// length at the limits of each piece, and FromDistance refines inside it with Newton, falling back to bisection where
// the speed is close to zero. Everything in double precision, whatever T is.
//
// Ownership: owns a copy of the spline. Immutable once built: safe to read from any thread.
template <SpatialCurvePoint T>
class ArcLengthSpline
{
public:
    // Default error of the length, relative to it.
    static constexpr double kDefaultTolerance = 1.0e-6;

    // relativeTolerance is clamped to [1e-12, 1e-1]. The subdivision has a maximum depth, so it always ends.
    explicit ArcLengthSpline(Spline<T> spline, double relativeTolerance = kDefaultTolerance);

    const Spline<T>& GetSpline() const noexcept { return m_spline; }
    double GetLength() const noexcept; // Zero if all the points coincide.

    // Between the parameter u of the spline and the distance from its start. Both clamp, or wrap if it is closed.
    // The start and the end are exact, and both functions are increasing.
    double ToDistance(double u) const noexcept;
    double ToParameter(double distance) const noexcept;

    T EvaluateAtDistance(double distance) const noexcept { return m_spline.Evaluate(ToParameter(distance)); }

private:
    Spline<T> m_spline;
    double m_tolerance;
    std::vector<double> m_parameters; // Limits of the pieces, from 0 to the maximum parameter.
    std::vector<double> m_distances; // Length up to each one.
};

extern template class ArcLengthSpline<glm::vec2>;
extern template class ArcLengthSpline<glm::vec3>;
extern template class ArcLengthSpline<glm::dvec3>;

} // namespace reality::core
