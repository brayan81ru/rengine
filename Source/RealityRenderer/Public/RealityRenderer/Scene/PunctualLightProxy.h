#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityRenderer/Scene/PunctualLightType.h>

#include <cstdint>

namespace reality::renderer
{

// A point or a spot light, as the Render Thread sees it. See SceneProxy. It is shaded as a point; the size of its source
// is for its shadows. The components that fill it are engine::PointLightComponent and SpotLightComponent.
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

    // Meters from the camera to the light at which the light, and only its shadow, have faded out. 0: no limit. The CVars have a
    // limit for all of them too, see r.Lights.MaxDistance and r.Shadows.Local.MaxDistance.
    float maxDistance = 0.0f;
    float maxShadowDistance = 0.0f;

    // For its shadows.
    float sourceRadius = 0.0f; // Meters, not negative: radius of what emits, which gives the size of the penumbras.
    bool isCastingShadows = true;
    bool isMovable = true; // false: it does not move, so what it sees of the static scene can be kept between frames.
    std::uint64_t objectId = 0; // The same in every frame, and of no other light: it identifies the light and its cached shadow
                                 // map. With isCastingShadows, two equal ones are a programming error.
};

} // namespace reality::renderer
