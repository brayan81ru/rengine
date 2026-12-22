#pragma once

#include <RealityCore/Curves/CubicBezier.h>
#include <RealityCore/Curves/CurvePoint.h>
#include <RealityCore/Math/Glm.h>

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace reality::core
{

// A chain of cubic segments. The parameter u goes from 0 to the number of segments: its integer part is the segment.
// An open spline clamps u; a closed one wraps it. NaN counts as 0.
//
// The factories return no spline if there are not enough points or some is not finite. A closed one adds the segment
// from the last point to the first, so do not repeat it.
//
// A value type, immutable once built: safe to read from any thread.
template <CurvePoint T>
class Spline
{
public:
    // Straight segments. At least 2 points; 3 if closed.
    [[nodiscard]] static std::optional<Spline> FromPolyline(std::span<const T> points, bool isClosed = false);

    // p0 c0 c1 p1 c2 c3 p2...: 3n + 1 points with n >= 1. It is closed if the last point equals the first.
    [[nodiscard]] static std::optional<Spline> FromBezier(std::span<const T> points);

    // One tangent for each point, with respect to u. At least 2 points.
    [[nodiscard]] static std::optional<Spline> FromHermite(std::span<const T> points, std::span<const T> tangents,
                                                           bool isClosed = false);

    // Passes through every point. At least 2; 3 if closed. The ends of an open one use a reflected point:
    // 2 * p[0] - p[1]. alpha as in CubicBezier::FromCatmullRom.
    [[nodiscard]] static std::optional<Spline> FromCatmullRom(std::span<const T> points, double alpha = 0.5,
                                                              bool isClosed = false);

    // Uniform cubic B-spline: continuous curvature, but it does not pass through the points. At least 4 points, which
    // give 3 segments less than points; 3 if closed, with one segment for each.
    [[nodiscard]] static std::optional<Spline> FromBSpline(std::span<const T> points, bool isClosed = false);

    T Evaluate(double u) const noexcept;
    T EvaluateDerivative(double u) const noexcept; // With respect to u. At a joint, that of the segment that starts.
    T EvaluateSecondDerivative(double u) const noexcept;

    bool IsClosed() const noexcept { return m_isClosed; }
    std::span<const CubicBezier<T>> GetSegments() const noexcept { return m_segments; } // At least one.
    double GetMaxParameter() const noexcept { return static_cast<double>(m_segments.size()); }

private:
    Spline() = default;

    std::vector<CubicBezier<T>> m_segments;
    bool m_isClosed = false;
};

extern template class Spline<float>;
extern template class Spline<double>;
extern template class Spline<glm::vec2>;
extern template class Spline<glm::vec3>;
extern template class Spline<glm::vec4>;
extern template class Spline<glm::dvec3>;

} // namespace reality::core
