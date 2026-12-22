#pragma once

#include <RealityCore/Curves/CurvePoint.h>
#include <RealityCore/Math/Glm.h>
#include <RealityCore/Math/WorldTransform.h>

namespace reality::core
{

// Intermediate values of a tween. Specialize it to animate another type. amount may be outside [0, 1]: some easings
// overshoot. ValueTween does not use it for the ends, so they need not be exact here.
template <class T>
struct TweenInterpolator
{
    static_assert(CurvePoint<T>, "Specialize TweenInterpolator for this type");

    static T Interpolate(const T& from, const T& to, double amount) noexcept
    {
        using Scalar = CurveScalar<T>;
        return from * static_cast<Scalar>(1.0 - amount) + to * static_cast<Scalar>(amount);
    }
};

// Rotations: slerp by the shortest path, normalized.
template <>
struct TweenInterpolator<glm::quat>
{
    static glm::quat Interpolate(const glm::quat& from, const glm::quat& to, double amount) noexcept;
};

template <>
struct TweenInterpolator<glm::dquat>
{
    static glm::dquat Interpolate(const glm::dquat& from, const glm::dquat& to, double amount) noexcept;
};

// Position, rotation and scale separately.
template <>
struct TweenInterpolator<WorldTransform>
{
    static WorldTransform Interpolate(const WorldTransform& from, const WorldTransform& to, double amount) noexcept;
};

} // namespace reality::core
