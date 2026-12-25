#pragma once

#include <cstdint>

namespace reality::editor
{

// On what a material is seen: the primitives of sys.Editor.Primitives.
enum class PreviewShape : std::uint8_t
{
    Sphere,
    Cube,
    Plane,
    Capsule,
    Count
};

} // namespace reality::editor
