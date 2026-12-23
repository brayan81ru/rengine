#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::engine
{

// A light so far away that all its rays are parallel, such as the Sun. They travel along the -Z of its entity, as
// in glTF (KHR_lights_punctual); its position and scale are ignored.
//
// Defaults and limits are those of Filament, LightManager (Apache 2.0).
//
// Plain data: change it freely. Threads: see World.
struct DirectionalLightComponent
{
    static constexpr float kMinAngularRadius = 0.25f;
    static constexpr float kMaxAngularRadius = 20.0f;

    glm::vec3 m_color{1.0f}; // Linear, with the primaries of sRGB. Not negative.

    // Lux, on a surface perpendicular to the rays. The Sun at noon gives about 100 000. Not negative.
    float m_illuminance = 100000.0f;

    // Degrees: half of what the disc covers in the sky. Clamped to the limits above when it is used. The one of the
    // Sun, seen from the Earth, goes from 0.526 to 0.545 according to Filament.
    float m_angularRadius = 0.545f;

    // Only one light has shadows in each frame: the brightest of those with this.
    bool m_castShadows = true;
};

} // namespace reality::engine
