// The integral of the specular BRDF over the hemisphere, for each view angle and roughness: renderer::DfgLut, where
// what it stores is explained.
//
// Adapted from Google Filament v1.82.0, DFV_Multiscatter of libs/ibl/src/CubemapIBL.cpp. Copyright (C) 2015 The Android
// Open Source Project, Apache License 2.0 (http://www.apache.org/licenses/LICENSE-2.0). See third_party/NOTICES.md.
#include "Core_PBR/Brdf.hlsli"

[[vk::binding(0, 0)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> g_Dfg;

static const uint SAMPLE_COUNT = 1024; // DfgLut::kSampleCount.

// Dammertz, "Hammersley Points on the Hemisphere", 2012.
float2 Hammersley(uint index)
{
    return float2(index / float(SAMPLE_COUNT), reversebits(index) * (0.5 / 0x80000000u));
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

[numthreads(8, 8, 1)]
void mainCS(uint3 id : SV_DispatchThreadID)
{
    uint2 size;
    g_Dfg.GetDimensions(size.x, size.y);
    const float2 coordinates = (id.xy + 0.5) / size;
    const float NoV = coordinates.x;
    const float roughness = coordinates.y * coordinates.y;
    const float3 v = float3(sqrt(1.0 - NoV * NoV), 0.0, NoV);

    float2 sum = 0.0;
    for (uint i = 0; i < SAMPLE_COUNT; ++i)
    {
        const float3 h = SampleGgx(Hammersley(i), roughness);
        const float VoH = saturate(dot(v, h));
        const float NoL = saturate(2.0 * VoH * h.z - v.z);
        if (NoL > 0.0)
        {
            const float visibility = VisibilitySmithGgxCorrelated(roughness, NoV, NoL) * NoL * (VoH / h.z);
            sum += visibility * float2(Pow5(1.0 - VoH), 1.0);
        }
    }
    g_Dfg[id.xy] = float4(sum * (4.0 / SAMPLE_COUNT), 0.0, 0.0);
}
