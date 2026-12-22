#pragma once

#include <RealityCore/Curves/CurvePoint.h>
#include <RealityCore/Math/Glm.h>

#include <cstdint>
#include <vector>

namespace reality::core
{

template <SpatialCurvePoint T>
class ArcLengthSpline;
template <CurvePoint T>
class Spline;

// Points of a spline, to draw it or to build geometry along it. Pure functions: safe from any thread.
template <SpatialCurvePoint T>
class SplineSampler
{
public:
    SplineSampler() = delete;

    // Points, by halving each segment only where it is needed, whose polyline is closer than maxError to the curve, in
    // its units. It includes both ends; if it is closed, the last point repeats the first. maxError must be positive, and each
    // segment has at most 1024 pieces. The flatness test must not be fooled by an inflection: use the distance of the
    // control points to the chord, which bounds that of the curve.
    [[nodiscard]] static std::vector<T> Flatten(const Spline<T>& spline, double maxError);

    // count points, at least 2, separated by the same length along the curve, from the start to the end.
    // A closed one does not repeat the first: the gap after the last is equal to the others.
    [[nodiscard]] static std::vector<T> SampleEvenly(const ArcLengthSpline<T>& spline, std::uint32_t count);
};

extern template class SplineSampler<glm::vec2>;
extern template class SplineSampler<glm::vec3>;
extern template class SplineSampler<glm::dvec3>;

} // namespace reality::core
