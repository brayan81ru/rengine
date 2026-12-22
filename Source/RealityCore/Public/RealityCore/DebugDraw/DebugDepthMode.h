#pragma once

#include <cstdint>

namespace reality::core
{

// How a debug primitive looks where the scene is in front of it. The shader uses the values, see
// Shaders/Gizmos/Gizmo.hlsli.
enum class DebugDepthMode : std::uint8_t
{
    Tested = 0, // Hidden, as any object.
    Dimmed = 1, // Visible, with the opacity multiplied by r.DebugDraw.OccludedOpacity.
    Always = 2, // As if there were nothing in front.

    Count
};

} // namespace reality::core
