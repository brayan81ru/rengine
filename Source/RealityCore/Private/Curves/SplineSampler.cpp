#include <RealityCore/Curves/SplineSampler.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Curves/ArcLengthSpline.h>
#include <RealityCore/Curves/Spline.h>

#include "Curves/CurvePointMath.h"

#include <algorithm>
#include <cmath>

namespace reality::core
{
namespace
{

constexpr int kMaxFlattenDepth = 10; // 1024 pieces.

double DistanceToChord(const glm::dvec3& point, const glm::dvec3& start, const glm::dvec3& end) noexcept
{
    const glm::dvec3 chord = end - start;
    const double squared = glm::dot(chord, chord);
    const double along = squared > 0.0 ? std::clamp(glm::dot(point - start, chord) / squared, 0.0, 1.0) : 0.0;
    const glm::dvec3 offset = point - (start + chord * along);
    return std::sqrt(glm::dot(offset, offset));
}

// Appends the points after the start of the segment. The curve stays in the convex hull of its control points, and
// the distance to a segment is convex, so that of the control points bounds that of the whole curve.
template <SpatialCurvePoint T>
void FlattenSegment(const CubicBezier<T>& segment, double maxError, int depth, std::vector<T>& points)
{
    const glm::dvec3 start = ToDVec3(segment.m_points[0]);
    const glm::dvec3 end = ToDVec3(segment.m_points[3]);
    const double error = std::max(DistanceToChord(ToDVec3(segment.m_points[1]), start, end),
                                  DistanceToChord(ToDVec3(segment.m_points[2]), start, end));
    if (depth >= kMaxFlattenDepth || !(error > maxError))
    {
        points.push_back(segment.m_points[3]);
        return;
    }

    const auto [first, second] = segment.Split(CurveScalar<T>(0.5));
    FlattenSegment(first, maxError, depth + 1, points);
    FlattenSegment(second, maxError, depth + 1, points);
}

} // namespace

template <SpatialCurvePoint T>
std::vector<T> SplineSampler<T>::Flatten(const Spline<T>& spline, double maxError)
{
    if (!(maxError > 0.0))
    {
        REALITY_ASSERT_MSG(maxError > 0.0, "The maximum error of a flattened spline must be positive");
        return {};
    }

    std::vector<T> points{spline.GetSegments().front().m_points[0]};
    for (const CubicBezier<T>& segment : spline.GetSegments())
    {
        FlattenSegment(segment, maxError, 0, points);
    }
    return points;
}

template <SpatialCurvePoint T>
std::vector<T> SplineSampler<T>::SampleEvenly(const ArcLengthSpline<T>& spline, std::uint32_t count)
{
    if (count < 2)
    {
        REALITY_ASSERT_MSG(count >= 2, "At least two samples are needed");
        return {};
    }

    const bool isClosed = spline.GetSpline().IsClosed();
    const double intervals = static_cast<double>(isClosed ? count : count - 1);
    std::vector<T> points;
    points.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i)
    {
        points.push_back(spline.EvaluateAtDistance(spline.GetLength() * (static_cast<double>(i) / intervals)));
    }
    return points;
}

template class SplineSampler<glm::vec2>;
template class SplineSampler<glm::vec3>;
template class SplineSampler<glm::dvec3>;

} // namespace reality::core
