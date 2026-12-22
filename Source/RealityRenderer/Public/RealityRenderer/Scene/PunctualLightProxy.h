#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityRenderer/Scene/PunctualLightType.h>

namespace reality::renderer
{

// A light with a position and no size, as the Render Thread sees it. See SceneProxy. Ticket 7.6; the components that fill
// it, with lumens and presets, are of the Ticket 9.1.
//
// Attenuation of Filament: illuminance = intensity * window / max(distance^2, 0.01^2), with
// window = saturate(1 - (distance / range)^4)^2, which makes it zero at the range. For a spot, also times
// saturate((cosAngle - cosOuter) / (cosInner - cosOuter))^2.
// Source: "Physically Based Rendering in Filament", 5.2.2, and shaders/src/surface_light_punctual.fs (Apache 2.0).
struct PunctualLightProxy
{
    glm::dvec3 position{0.0}; // World space.
    glm::vec3 direction{0.0f, -1.0f, 0.0f}; // In which a spot looks, world space, normalized.
    glm::vec3 color{1.0f}; // Linear, with the primaries of sRGB.
    float intensity = 0.0f; // Candelas, in the direction of the light. Without the exposure. Not drawn if it is zero.
    float range = 10.0f; // Meters, greater than zero. It limits the work, not the energy: far enough not to be seen.

    // Half angles of the cone of a spot, in radians: 0 <= inner < outer <= pi / 2.
    float innerAngle = 0.0f;
    float outerAngle = 0.785398f;
    PunctualLightType type = PunctualLightType::Point;
};

} // namespace reality::renderer
