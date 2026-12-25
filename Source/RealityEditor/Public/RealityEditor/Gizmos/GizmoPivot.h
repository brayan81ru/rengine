#pragma once

#include <cstdint>

namespace reality::editor
{

// Around what several entities turn and grow.
enum class GizmoPivot : std::uint8_t
{
    Center, // The average of their positions: where the gizmo is drawn.
    Individual, // Each one around its own; the gizmo is drawn in the active one.
};

} // namespace reality::editor
