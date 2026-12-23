// The light of a point or a spot light on a surface with Core_PBR.
//
// Adapted from Google Filament v1.82.0, shaders/src/surface_light_punctual.fs. Copyright (C) The Android Open Source
// Project, Apache License 2.0 (http://www.apache.org/licenses/LICENSE-2.0). See third_party/NOTICES.md. Explained in
// "Physically Based Rendering in Filament", 5.2.2; the window is of Karis, "Real Shading in Unreal Engine 4", 2013.
#ifndef REALITY_LIGHTING_PUNCTUAL_LIGHT_HLSLI
#define REALITY_LIGHTING_PUNCTUAL_LIGHT_HLSLI

#include "Core_PBR/Brdf.hlsli"

// ShaderTypes/PunctualLightData.h, where each field is explained: the build fails if their layouts differ.
struct PunctualLightData
{
    float3 position;
    float inverseSquaredRange;
    float3 intensity; // With the exposure.
    float range;
    float3 direction;
    float angleScale;
    float angleOffset;
    float cosOuterAngle;
    float sinOuterAngle;
    float reserved0;
};

static const float PUNCTUAL_LIGHT_MIN_SQUARED_DISTANCE = 0.01 * 0.01; // Of Filament: the light is never nearer.

// Illuminance, perpendicular to the light, over its intensity. l: towards the light, normalized.
float GetPunctualAttenuation(PunctualLightData light, float3 l, float squaredDistance)
{
    const float factor = squaredDistance * light.inverseSquaredRange;
    const float window = saturate(1.0 - factor * factor);
    const float cone = saturate(dot(light.direction, -l) * light.angleScale + light.angleOffset);
    return window * window * cone * cone / max(squaredDistance, PUNCTUAL_LIGHT_MIN_SQUARED_DISTANCE);
}

// The luminance towards v, with the exposure. position: of the surface, relative to the camera. reflectance: of
// MixReflectance.
float3 ShadePunctualLight(PunctualLightData light, float3 position, BrdfParameters brdf, float3 n, float3 v,
                          SpecularReflectance reflectance)
{
    const float3 toLight = light.position - position;
    const float squaredDistance = dot(toLight, toLight);
    const float3 l = BrdfNormalize(toLight);
    const float attenuation = GetPunctualAttenuation(light, l, squaredDistance);
    if (attenuation <= 0.0 || dot(n, l) <= 0.0)
    {
        return 0.0;
    }
    return ShadeDirection(brdf, n, v, l, reflectance) * (light.intensity * attenuation);
}

#endif // REALITY_LIGHTING_PUNCTUAL_LIGHT_HLSLI
