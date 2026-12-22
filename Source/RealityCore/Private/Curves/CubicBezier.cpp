#include <RealityCore/Curves/CubicBezier.h>

#include "Curves/CurvePointMath.h"

#include <cmath>

namespace reality::core
{
namespace
{

// Knot interval of a Catmull-Rom spline: the distance between two points to the power alpha.
template <CurvePoint T>
CurveScalar<T> KnotInterval(const T& a, const T& b, CurveScalar<T> alpha) noexcept
{
    using Scalar = CurveScalar<T>;
    if (alpha == Scalar(0))
    {
        return Scalar(1);
    }

    const T difference = b - a;
    Scalar squared;
    if constexpr (std::is_floating_point_v<T>)
    {
        squared = difference * difference;
    }
    else
    {
        squared = glm::dot(difference, difference);
    }

    // Square roots are exact to the last bit everywhere; a general power is not.
    if (alpha == Scalar(0.5))
    {
        return std::sqrt(std::sqrt(squared));
    }
    if (alpha == Scalar(1))
    {
        return std::sqrt(squared);
    }
    return squared == Scalar(0) ? Scalar(0) : std::pow(squared, alpha * Scalar(0.5));
}

} // namespace

template <CurvePoint T>
CubicBezier<T> CubicBezier<T>::FromLine(const T& start, const T& end) noexcept
{
    return {{start, ExactLerp(start, end, Scalar(1) / Scalar(3)), ExactLerp(start, end, Scalar(2) / Scalar(3)), end}};
}

template <CurvePoint T>
CubicBezier<T> CubicBezier<T>::FromQuadratic(const T& start, const T& control, const T& end) noexcept
{
    const Scalar ratio = Scalar(2) / Scalar(3);
    return {{start, ExactLerp(start, control, ratio), ExactLerp(end, control, ratio), end}};
}

template <CurvePoint T>
CubicBezier<T> CubicBezier<T>::FromHermite(const T& start, const T& startTangent, const T& end,
                                           const T& endTangent) noexcept
{
    return {{start, T(start + startTangent / Scalar(3)), T(end - endTangent / Scalar(3)), end}};
}

template <CurvePoint T>
CubicBezier<T> CubicBezier<T>::FromCatmullRom(const T& p0, const T& p1, const T& p2, const T& p3,
                                              Scalar alpha) noexcept
{
    const Scalar d2 = KnotInterval(p1, p2, alpha);
    if (d2 == Scalar(0))
    {
        return {{p1, p1, p1, p1}};
    }
    Scalar d1 = KnotInterval(p0, p1, alpha);
    Scalar d3 = KnotInterval(p2, p3, alpha);
    d1 = d1 == Scalar(0) ? d2 : d1;
    d3 = d3 == Scalar(0) ? d2 : d3;

    // Derivatives of the Barry-Goldman pyramid at both ends, with respect to the parameter of the segment.
    const T startTangent = T((T((p1 - p0) / d1) - T((p2 - p0) / (d1 + d2)) + T((p2 - p1) / d2)) * d2);
    const T endTangent = T((T((p2 - p1) / d2) - T((p3 - p1) / (d2 + d3)) + T((p3 - p2) / d3)) * d2);
    return FromHermite(p1, startTangent, p2, endTangent);
}

template <CurvePoint T>
CubicBezier<T> CubicBezier<T>::FromBSpline(const T& p0, const T& p1, const T& p2, const T& p3) noexcept
{
    // Written with differences, so that coincident points give exactly that point, and the end of a segment has the
    // same bits as the start of the next one.
    const Scalar third = Scalar(1) / Scalar(3);
    return {{T(p1 + T((p0 - p1) + (p2 - p1)) / Scalar(6)), ExactLerp(p1, p2, third), ExactLerp(p2, p1, third),
             T(p2 + T((p1 - p2) + (p3 - p2)) / Scalar(6))}};
}

template <CurvePoint T>
T CubicBezier<T>::Evaluate(Scalar t) const noexcept
{
    const T q0 = ExactLerp(m_points[0], m_points[1], t);
    const T q1 = ExactLerp(m_points[1], m_points[2], t);
    const T q2 = ExactLerp(m_points[2], m_points[3], t);
    return ExactLerp(ExactLerp(q0, q1, t), ExactLerp(q1, q2, t), t);
}

template <CurvePoint T>
T CubicBezier<T>::EvaluateDerivative(Scalar t) const noexcept
{
    const T d0 = m_points[1] - m_points[0];
    const T d1 = m_points[2] - m_points[1];
    const T d2 = m_points[3] - m_points[2];
    return T(ExactLerp(ExactLerp(d0, d1, t), ExactLerp(d1, d2, t), t) * Scalar(3));
}

template <CurvePoint T>
T CubicBezier<T>::EvaluateSecondDerivative(Scalar t) const noexcept
{
    const T s0 = (m_points[2] - m_points[1]) - (m_points[1] - m_points[0]);
    const T s1 = (m_points[3] - m_points[2]) - (m_points[2] - m_points[1]);
    return T(ExactLerp(s0, s1, t) * Scalar(6));
}

template <CurvePoint T>
std::pair<CubicBezier<T>, CubicBezier<T>> CubicBezier<T>::Split(Scalar t) const noexcept
{
    const T q0 = ExactLerp(m_points[0], m_points[1], t);
    const T q1 = ExactLerp(m_points[1], m_points[2], t);
    const T q2 = ExactLerp(m_points[2], m_points[3], t);
    const T r0 = ExactLerp(q0, q1, t);
    const T r1 = ExactLerp(q1, q2, t);
    const T middle = ExactLerp(r0, r1, t);
    return {CubicBezier{{m_points[0], q0, r0, middle}}, CubicBezier{{middle, r1, q2, m_points[3]}}};
}

template struct CubicBezier<float>;
template struct CubicBezier<double>;
template struct CubicBezier<glm::vec2>;
template struct CubicBezier<glm::vec3>;
template struct CubicBezier<glm::vec4>;
template struct CubicBezier<glm::dvec3>;

} // namespace reality::core
