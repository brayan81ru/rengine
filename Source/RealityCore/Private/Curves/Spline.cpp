#include <RealityCore/Curves/Spline.h>

#include "Curves/CurvePointMath.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <utility>
#include <vector>

namespace reality::core
{
namespace
{

template <CurvePoint T>
bool AreFinite(std::span<const T> points) noexcept
{
    return std::ranges::all_of(points, [](const T& point) { return IsFinitePoint(point); });
}

// Finite input may still overflow while building a segment.
template <CurvePoint T>
bool AreFiniteSegments(const std::vector<CubicBezier<T>>& segments) noexcept
{
    return std::ranges::all_of(segments, [](const CubicBezier<T>& segment)
                               { return AreFinite(std::span<const T>(segment.m_points)); });
}

template <CurvePoint T>
struct LocalParameter
{
    const CubicBezier<T>& m_segment;
    CurveScalar<T> m_t;
};

template <CurvePoint T>
LocalParameter<T> Locate(std::span<const CubicBezier<T>> segments, bool isClosed, double u) noexcept
{
    const double count = static_cast<double>(segments.size());
    if (isClosed)
    {
        u = std::fmod(u, count); // NaN for an infinite u.
        u = u < 0.0 ? u + count : u;
        u = u >= count ? 0.0 : u;
    }
    u = u > 0.0 ? std::min(u, count) : 0.0; // Also NaN.

    const std::size_t index = std::min(static_cast<std::size_t>(u), segments.size() - 1);
    return {segments[index], static_cast<CurveScalar<T>>(u - static_cast<double>(index))};
}

} // namespace

template <CurvePoint T>
std::optional<Spline<T>> Spline<T>::FromPolyline(std::span<const T> points, bool isClosed)
{
    if (points.size() < (isClosed ? 3u : 2u) || !AreFinite(points))
    {
        return std::nullopt;
    }

    Spline spline;
    spline.m_isClosed = isClosed;
    const std::size_t count = isClosed ? points.size() : points.size() - 1;
    spline.m_segments.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        spline.m_segments.push_back(CubicBezier<T>::FromLine(points[i], points[(i + 1) % points.size()]));
    }
    return AreFiniteSegments(spline.m_segments) ? std::optional(std::move(spline)) : std::nullopt;
}

template <CurvePoint T>
std::optional<Spline<T>> Spline<T>::FromBezier(std::span<const T> points)
{
    if (points.size() < 4 || (points.size() - 1) % 3 != 0 || !AreFinite(points))
    {
        return std::nullopt;
    }

    Spline spline;
    spline.m_isClosed = points.front() == points.back();
    spline.m_segments.reserve((points.size() - 1) / 3);
    for (std::size_t i = 0; i + 3 < points.size(); i += 3)
    {
        spline.m_segments.push_back({{points[i], points[i + 1], points[i + 2], points[i + 3]}});
    }
    return std::optional(std::move(spline));
}

template <CurvePoint T>
std::optional<Spline<T>> Spline<T>::FromHermite(std::span<const T> points, std::span<const T> tangents, bool isClosed)
{
    if (points.size() < 2 || tangents.size() != points.size() || !AreFinite(points) || !AreFinite(tangents))
    {
        return std::nullopt;
    }

    Spline spline;
    spline.m_isClosed = isClosed;
    const std::size_t count = isClosed ? points.size() : points.size() - 1;
    spline.m_segments.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        const std::size_t next = (i + 1) % points.size();
        spline.m_segments.push_back(CubicBezier<T>::FromHermite(points[i], tangents[i], points[next], tangents[next]));
    }
    return AreFiniteSegments(spline.m_segments) ? std::optional(std::move(spline)) : std::nullopt;
}

template <CurvePoint T>
std::optional<Spline<T>> Spline<T>::FromCatmullRom(std::span<const T> points, double alpha, bool isClosed)
{
    using Scalar = CurveScalar<T>;
    if (points.size() < (isClosed ? 3u : 2u) || !std::isfinite(alpha) || !AreFinite(points))
    {
        return std::nullopt;
    }

    Spline spline;
    spline.m_isClosed = isClosed;
    const std::size_t size = points.size();
    const std::size_t count = isClosed ? size : size - 1;
    spline.m_segments.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        const T& p1 = points[i];
        const T& p2 = points[(i + 1) % size];
        const T p0 = isClosed || i > 0 ? points[(i + size - 1) % size] : T(p1 * Scalar(2) - p2);
        const T p3 = isClosed || i + 2 < size ? points[(i + 2) % size] : T(p2 * Scalar(2) - p1);
        spline.m_segments.push_back(CubicBezier<T>::FromCatmullRom(p0, p1, p2, p3, static_cast<Scalar>(alpha)));
    }
    return AreFiniteSegments(spline.m_segments) ? std::optional(std::move(spline)) : std::nullopt;
}

template <CurvePoint T>
std::optional<Spline<T>> Spline<T>::FromBSpline(std::span<const T> points, bool isClosed)
{
    if (points.size() < (isClosed ? 3u : 4u) || !AreFinite(points))
    {
        return std::nullopt;
    }

    Spline spline;
    spline.m_isClosed = isClosed;
    const std::size_t size = points.size();
    const std::size_t count = isClosed ? size : size - 3;
    spline.m_segments.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        spline.m_segments.push_back(CubicBezier<T>::FromBSpline(points[i], points[(i + 1) % size],
                                                                points[(i + 2) % size], points[(i + 3) % size]));
    }
    return AreFiniteSegments(spline.m_segments) ? std::optional(std::move(spline)) : std::nullopt;
}

template <CurvePoint T>
T Spline<T>::Evaluate(double u) const noexcept
{
    const auto local = Locate<T>(m_segments, m_isClosed, u);
    return local.m_segment.Evaluate(local.m_t);
}

template <CurvePoint T>
T Spline<T>::EvaluateDerivative(double u) const noexcept
{
    const auto local = Locate<T>(m_segments, m_isClosed, u);
    return local.m_segment.EvaluateDerivative(local.m_t);
}

template <CurvePoint T>
T Spline<T>::EvaluateSecondDerivative(double u) const noexcept
{
    const auto local = Locate<T>(m_segments, m_isClosed, u);
    return local.m_segment.EvaluateSecondDerivative(local.m_t);
}

template class Spline<float>;
template class Spline<double>;
template class Spline<glm::vec2>;
template class Spline<glm::vec3>;
template class Spline<glm::vec4>;
template class Spline<glm::dvec3>;

} // namespace reality::core
