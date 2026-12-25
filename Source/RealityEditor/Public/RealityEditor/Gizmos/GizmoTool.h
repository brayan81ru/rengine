#pragma once

#include <cstdint>

namespace reality::editor
{

// What the gizmo does.
enum class GizmoTool : std::uint8_t
{
    Select, // There is no gizmo.
    Translate,
    Rotate,
    Scale,
};

} // namespace reality::editor
