#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityEngine/Light/LightUnit.h>

namespace reality::engine
{

// A light that emits in a cone from the position of its entity, along its -Z, as in glTF (KHR_lights_punctual). Its
// scale is ignored. The mobility of the entity tells what of its shadows can be cached.
//
// Units, attenuation, default cone and clamps are those of Filament, LightManager and "Physically Based Rendering in
// Filament", 5.2.2 (Apache 2.0). See PunctualPhotometry and renderer::PunctualLightProxy.
//
// Plain data: change it freely. Threads: see World.
struct SpotLightComponent
{
    glm::vec3 m_color{1.0f}; // As PointLightComponent::m_color.

    float m_intensity = 800.0f; // In m_unit. Not negative. 0: off.
    LightUnit m_unit = LightUnit::Lumen;
    float m_range = 10.0f;        // Meters. As PointLightComponent::m_range.
    float m_sourceRadius = 0.03f; // Meters. As PointLightComponent::m_sourceRadius.
    float m_maxDistance = 0.0f; // Meters. As PointLightComponent::m_maxDistance.
    float m_maxShadowDistance = 0.0f;

    // Degrees from the axis of the cone: full light inside of the inner one and none outside of the outer one. When used,
    // both are clamped to [0.5, 90] and the inner one to the outer one.
    float m_innerAngle = 33.75f;
    float m_outerAngle = 45.0f;

    // Only with LightUnit::Lumen. true: the lumens go into the cone, so a narrower cone is brighter, as a reflector does
    // (FOCUSED_SPOT of Filament). false: the candelas do not change with the cone (SPOT of Filament), easier to
    // author but not conserving energy.
    bool m_isFocused = true;

    bool m_castShadows = true;
};

} // namespace reality::engine
