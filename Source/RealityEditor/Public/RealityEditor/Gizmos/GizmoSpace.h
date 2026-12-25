#pragma once

#include <cstdint>

namespace reality::editor
{

// The axes of the gizmo.
enum class GizmoSpace : std::uint8_t
{
    World,
    Local, // Those of the active entity. Scale always uses them: a scale along other axes would need shear.
};

} // namespace reality::editor
