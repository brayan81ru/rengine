#pragma once

#include <RealityCore/CurveParams/CurveKey.h>
#include <RealityCore/Math/Glm.h>

#include <span>

namespace reality::core
{

// Computes the tangents of keys that are already sorted by strictly increasing time, for whoever does not want to
// write them. It changes only the tangents, not the interpolation. Pure functions: safe from any thread.
template <CurveParamValue T>
class CurveTangents
{
public:
    CurveTangents() = delete;

    // Non-uniform Catmull-Rom: the slope of the parabola through each key and its neighbours. It may overshoot the
    // values of the keys. The ends take the slope of their only segment.
    static void ComputeSmooth(std::span<CurveKey<T>> keys) noexcept;

    // Never exceeds the values of the keys between them, component by component: for opacities and other magnitudes
    // with limits. Source: F. N. Fritsch, R. E. Carlson, "Monotone piecewise cubic interpolation", 1980.
    static void ComputeMonotone(std::span<CurveKey<T>> keys) noexcept;
};

extern template class CurveTangents<float>;
extern template class CurveTangents<glm::vec2>;
extern template class CurveTangents<glm::vec3>;
extern template class CurveTangents<glm::vec4>;

} // namespace reality::core
