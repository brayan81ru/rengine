#pragma once

#include <cstdint>

namespace reality::editor
{

// What the menu "Create" can create. See EntityTemplates. The order is the one of the menu.
enum class EntityTemplate : std::uint8_t
{
    Empty,
    Cube,
    Sphere,
    Plane,
    Capsule,
    Camera,
    DirectionalLight,
    PointLight,
    SpotLight,
    Count,
};

} // namespace reality::editor
