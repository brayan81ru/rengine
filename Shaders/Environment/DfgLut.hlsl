// The integral of the specular BRDF over the hemisphere, for each view angle and roughness: renderer::DfgLut, where
// what it stores is explained.
//
// Adapted from Google Filament v1.82.0, DFV_Multiscatter of libs/ibl/src/CubemapIBL.cpp. Copyright (C) 2015 The Android
// Open Source Project, Apache License 2.0 (http://www.apache.org/licenses/LICENSE-2.0). See third_party/NOTICES.md.
#include "Core_PBR/Brdf.hlsli"
#include "Environment/ImportanceSampling.hlsli"

[[vk::binding(0, 0)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> g_Dfg;

static const uint SAMPLE_COUNT = 1024; // DfgLut::kSampleCount.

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
        const float3 h = SampleGgx(Hammersley(i, SAMPLE_COUNT), roughness);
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
