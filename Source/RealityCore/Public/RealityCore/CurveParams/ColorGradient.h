#pragma once

#include <RealityCore/CurveParams/ParameterCurve.h>
#include <RealityCore/Math/Glm.h>

namespace reality::core
{

class TypeRegistry;

// Color and opacity along a time, each with its own keys. A reflected value type.
//
// Colors are linear, with the sRGB primaries, and may be greater than 1 (HDR): a tool that shows sRGB converts them.
// They are interpolated in that linear space.
struct ColorGradient
{
    ParameterCurve<glm::vec3> m_color; // White without keys.
    ParameterCurve<float> m_opacity; // 1 without keys.

    // Color in rgb and opacity in a, not premultiplied. Negative colors become 0, and the opacity is clamped to
    // [0, 1], because cubic segments may overshoot.
    glm::vec4 Evaluate(float time) const noexcept;

    float GetStartTime() const noexcept; // The lowest of both curves, ignoring one without keys.
    float GetEndTime() const noexcept; // The highest.

    bool IsValid() const noexcept; // See ParameterCurve::IsValid.

    static void RegisterType(TypeRegistry& registry); // For CurveParamTypes.
};

} // namespace reality::core
