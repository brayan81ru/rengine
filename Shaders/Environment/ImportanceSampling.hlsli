// The samples of the integrals of the specular BRDF.
//
// Adapted from Google Filament v1.82.0, hammersley and hemisphereImportanceSampleDggx of libs/ibl. Copyright (C) 2015
// The Android Open Source Project, Apache License 2.0 (http://www.apache.org/licenses/LICENSE-2.0). See
// third_party/NOTICES.md.
#ifndef REALITY_ENVIRONMENT_IMPORTANCE_SAMPLING_HLSLI
#define REALITY_ENVIRONMENT_IMPORTANCE_SAMPLING_HLSLI

#include "Core_PBR/Brdf.hlsli"

// Dammertz, "Hammersley Points on the Hemisphere", 2012.
float2 Hammersley(uint index, uint sampleCount)
{
    return float2(index / float(sampleCount), reversebits(index) * (0.5 / 0x80000000u));
}

// A microfacet normal with a probability density of D * NoH, around +Z.
// Karis, "Real Shading in Unreal Engine 4", SIGGRAPH 2013.
float3 SampleGgx(float2 u, float roughness)
{
    const float phi = 2.0 * BRDF_PI * u.x;
    const float cosTheta2 = (1.0 - u.y) / (1.0 + (roughness + 1.0) * ((roughness - 1.0) * u.y));
    const float sinTheta = sqrt(saturate(1.0 - cosTheta2));
    return float3(sinTheta * cos(phi), sinTheta * sin(phi), sqrt(cosTheta2));
}

#endif // REALITY_ENVIRONMENT_IMPORTANCE_SAMPLING_HLSLI
