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
    uint shadow; // LocalShadowData, or PUNCTUAL_LIGHT_NO_SHADOW.
};

static const uint PUNCTUAL_LIGHT_NO_SHADOW = 0xFFFFFFFF; // LocalShadowView::kNoShadow.
static const float PUNCTUAL_LIGHT_MIN_SQUARED_DISTANCE = 0.01 * 0.01; // Of Filament: the light is never nearer.

// Illuminance, perpendicular to the light, over its intensity. l: towards the light, normalized.
float GetPunctualAttenuation(PunctualLightData light, float3 l, float squaredDistance)
{
    const float factor = squaredDistance * light.inverseSquaredRange;
    const float window = saturate(1.0 - factor * factor);
    const float cone = saturate(dot(light.direction, -l) * light.angleScale + light.angleOffset);
    return window * window * cone * cone / max(squaredDistance, PUNCTUAL_LIGHT_MIN_SQUARED_DISTANCE);
}

// What the light gives to a point, before its shadow and its BRDF.
struct PunctualIncidence
{
    float3 l; // Towards the light, normalized.
    float attenuation; // 0: nothing reaches it, so there is no need to go on.
};

// position: of the surface, relative to the camera. n: its shading normal.
PunctualIncidence GetPunctualIncidence(PunctualLightData light, float3 position, float3 n)
{
    const float3 toLight = light.position - position;
    PunctualIncidence incidence;
    incidence.l = BrdfNormalize(toLight);
    incidence.attenuation =
        dot(n, incidence.l) > 0.0 ? GetPunctualAttenuation(light, incidence.l, dot(toLight, toLight)) : 0.0;
    return incidence;
}

// The luminance towards v, with the exposure. reflectance: of MixReflectance.
float3 ShadePunctualLight(PunctualLightData light, PunctualIncidence incidence, BrdfParameters brdf, float3 n, float3 v,
                          SpecularReflectance reflectance)
{
    return ShadeDirection(brdf, n, v, incidence.l, reflectance) * (light.intensity * incidence.attenuation);
}

#endif // REALITY_LIGHTING_PUNCTUAL_LIGHT_HLSLI
