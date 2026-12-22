// Direct light on a surface with Core_PBR.
//
// Adapted from Google Filament v1.82.0, shaders/src/surface_light_directional.fs and surface_shading_model_standard.fs.
// Copyright (C) The Android Open Source Project, Apache License 2.0 (http://www.apache.org/licenses/LICENSE-2.0). See
// third_party/NOTICES.md. Unlike there, the disc of the light only moves the specular: the diffuse is that of its
// center.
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

struct LightingConstants
{
    DirectionalLightData directionalLights[LIGHTING_MAX_DIRECTIONAL_LIGHTS];
    uint directionalLightCount;
};

// The direction of the disc of the light that is nearest to the reflection. reflected: normalized.
// Source: Lagarde and de Rousiers, "Moving Frostbite to PBR", SIGGRAPH 2014, listing 15, as sampleSunAreaLight of
// Filament.
float3 GetSpecularLightDirection(DirectionalLightData light, float3 reflected)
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

// The luminance towards v, with the exposure. energyCompensation: only of the specular.
float3 ShadeDirectionalLight(DirectionalLightData light, BrdfParameters brdf, float3 n, float3 v,
                             float3 energyCompensation)
{
    const float NoV = dot(n, v);
    const float3 l = GetSpecularLightDirection(light, 2.0 * NoV * n - v);
    const float NoL = saturate(dot(n, l));
    const float3 specular =
        SpecularBrdf(brdf, n, v, l, max(NoV, BRDF_MIN_NOV), NoL) * energyCompensation * NoL;
    const float3 diffuse = DiffuseBrdf(brdf) * saturate(dot(n, light.toLight));
    return (diffuse + specular) * light.illuminance;
}

#endif // REALITY_LIGHTING_LIGHTING_HLSLI
