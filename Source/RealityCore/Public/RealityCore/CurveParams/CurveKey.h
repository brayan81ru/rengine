#pragma once

#include <RealityCore/CurveParams/CurveInterpolation.h>
#include <RealityCore/Curves/CurvePoint.h>
#include <RealityCore/Math/Glm.h>

#include <concepts>

namespace reality::core
{

// Types of the values of a parameter curve. Rotations are not one of them: they are interpolated as such by the
// animation system.
template <class T>
concept CurveParamValue =
    std::same_as<T, float> || std::same_as<T, glm::vec2> || std::same_as<T, glm::vec3> || std::same_as<T, glm::vec4>;

// Key of a ParameterCurve. A reflected POD.
template <CurveParamValue T>
struct CurveKey
{
    // Seconds, or whatever the curve depends on: the normalized age of a particle, a speed.
    float m_time = 0.0f;
    T m_value = T(0.0f);
    // Slopes, in value units for each unit of time, of the segments before and after the key. Only for Cubic segments.
    T m_arriveTangent = T(0.0f);
    T m_leaveTangent = T(0.0f);
    CurveInterpolation m_interpolation = CurveInterpolation::Linear; // Of the segment that starts in this key.
};

} // namespace reality::core
