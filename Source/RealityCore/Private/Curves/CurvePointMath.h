#pragma once

#include <RealityCore/Curves/CurvePoint.h>
#include <RealityCore/Math/Glm.h>

#include <cmath>
#include <type_traits>

namespace reality::core
{

// Helpers shared by the curves. Only basic arithmetic, so that every platform gets the same bits.

// Exactly a at 0, b at 1, and a when both are equal.
template <CurvePoint T>
T ExactLerp(const T& a, const T& b, CurveScalar<T> t) noexcept
{
    using Scalar = CurveScalar<T>;
    return t < Scalar(0.5) ? T(a + (b - a) * t) : T(b - (b - a) * (Scalar(1) - t));
}

template <CurvePoint T>
bool IsFinitePoint(const T& point) noexcept
{
    if constexpr (std::is_floating_point_v<T>)
    {
        return std::isfinite(point);
    }
    else
    {
        for (glm::length_t i = 0; i < T::length(); ++i)
        {
            if (!std::isfinite(point[i]))
            {
                return false;
            }
        }
        return true;
    }
}

// A spatial point in double precision, with z = 0 if it has only two components.
inline glm::dvec3 ToDVec3(const glm::vec2& point) noexcept
{
    return glm::dvec3(static_cast<double>(point.x), static_cast<double>(point.y), 0.0);
}

inline glm::dvec3 ToDVec3(const glm::vec3& point) noexcept
{
    return glm::dvec3(point);
}

inline glm::dvec3 ToDVec3(const glm::dvec3& point) noexcept
{
    return point;
}

} // namespace reality::core
