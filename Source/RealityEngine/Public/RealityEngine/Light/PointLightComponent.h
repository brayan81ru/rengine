#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityEngine/Light/LightUnit.h>

namespace reality::engine
{

// A light that emits the same in all directions from the position of its entity, such as a bulb. Its rotation and scale
// are ignored. The mobility of the entity tells what of its shadows can be cached.
//
// Units, attenuation and clamps are those of Filament, LightManager and "Physically Based Rendering in Filament", 5.2.2
// (Apache 2.0). See PunctualPhotometry and renderer::PunctualLightProxy. LightPresets has calibrated values.
//
// Plain data: change it freely. Threads: see World.
struct PointLightComponent
{
    // Linear, with the primaries of sRGB. Not negative. It multiplies the intensity: the lumens or candelas below are
    // those of a white light. core::ColorTemperature gives the color of a lamp.
    glm::vec3 m_color{1.0f};

    float m_intensity = 800.0f; // In m_unit. Not negative. 0: off. The default is a bulb of 60 W.
    LightUnit m_unit = LightUnit::Lumen;

    // Meters. Where its light fades to zero. It limits the work, not the energy: far enough not to be seen. 0: off.
    float m_range = 10.0f;

    // Meters: radius of what emits, such as the glass of a bulb. It gives the size of the penumbras of its shadows;
    // the shading is that of a point. Not negative. 0: hard shadows.
    float m_sourceRadius = 0.03f;

    // Meters from the camera at which the light, and only its shadow, are gone. Both fade before. 0: no limit. They save
    // work far away, but without its shadow a light goes through walls: when in doubt, limit the light. The CVars
    // r.Lights.MaxDistance and r.Shadows.Local.MaxDistance limit all of them.
    float m_maxDistance = 0.0f;
    float m_maxShadowDistance = 0.0f;

    bool m_castShadows = true;
};

} // namespace reality::engine
