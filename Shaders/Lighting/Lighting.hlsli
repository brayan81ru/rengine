// Direct light on a surface with Core_PBR.
//
// Adapted from Google Filament v1.82.0, shaders/src/surface_light_directional.fs and surface_shading_model_standard.fs.
// Copyright (C) The Android Open Source Project, Apache License 2.0 (http://www.apache.org/licenses/LICENSE-2.0). See
// third_party/NOTICES.md.
#ifndef REALITY_LIGHTING_LIGHTING_HLSLI
#define REALITY_LIGHTING_LIGHTING_HLSLI

#include "Core_PBR/Brdf.hlsli"

// ShaderTypes/DirectionalLightData.h and LightingConstants.h, where each field is explained: the build fails if their
// layouts differ.
struct DirectionalLightData
{
    float3 toLight;
    float cosAngularRadius;
    float3 illuminance; // With the exposure.
    float sinAngularRadius;
};

static const uint LIGHTING_MAX_DIRECTIONAL_LIGHTS = 4;
static const uint LIGHTING_NO_LIGHT = 0xFFFFFFFF;

struct LightingConstants
{
    DirectionalLightData directionalLights[LIGHTING_MAX_DIRECTIONAL_LIGHTS];
    uint directionalLightCount;
    uint shadowedDirectionalLight; // The one of the visibility of the Sun, or LIGHTING_NO_LIGHT.
};

// The direction of the disc of the light that is nearest to the reflection, for both lobes. reflected: normalized.
// Source: Lagarde and de Rousiers, "Moving Frostbite to PBR", SIGGRAPH 2014, listing 15, as sampleSunAreaLight of
// Filament.
float3 GetNearestLightDirection(DirectionalLightData light, float3 reflected)
{
    // A point. The cosine cannot tell apart angles of less than 0.02 degrees.
    if (light.sinAngularRadius <= 0.0)
    {
        return light.toLight;
    }
    const float LoR = dot(light.toLight, reflected);
    if (LoR >= light.cosAngularRadius)
    {
        return reflected;
    }
    const float3 side = BrdfNormalize(reflected - LoR * light.toLight);
    return normalize(light.toLight * light.cosAngularRadius + side * light.sinAngularRadius);
}

// The luminance towards v, with the exposure. reflectance: of MixReflectance.
float3 ShadeDirectionalLight(DirectionalLightData light, BrdfParameters brdf, float3 n, float3 v,
                             SpecularReflectance reflectance)
{
    const float NoV = dot(n, v);
    const float3 l = GetNearestLightDirection(light, 2.0 * NoV * n - v);
    return ShadeDirection(brdf, n, v, l, reflectance) * light.illuminance;
}

#endif // REALITY_LIGHTING_LIGHTING_HLSLI
