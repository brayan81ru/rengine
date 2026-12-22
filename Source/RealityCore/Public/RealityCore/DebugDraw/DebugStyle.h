#pragma once

#include <RealityCore/DebugDraw/DebugDepthMode.h>
#include <RealityCore/Math/Glm.h>

namespace reality::core
{

// How a debug primitive is drawn. A value type.
struct DebugStyle
{
    // Linear, in [0, 1], and opacity, not premultiplied. It is a color of the screen: neither light nor exposure
    // change it. ColorText converts from "#RRGGBB".
    glm::vec4 m_color{1.0f};

    float m_thickness = 2.0f; // Of the lines, in pixels, at any distance. Under one, the line fades instead.
    DebugDepthMode m_depthMode = DebugDepthMode::Tested;

    // Seconds that it stays. Zero: one frame, for what is drawn again in each one. Logic with a fixed step, which
    // does not run in every frame, needs at least the length of its step.
    float m_duration = 0.0f;
};

} // namespace reality::core
