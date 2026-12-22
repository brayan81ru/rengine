// Filters an equirectangular environment: renderer::EnvironmentPrefilter, where the passes are explained.
//
// SpecularCS is adapted from Google Filament v1.82.0, roughnessFilter of libs/ibl/src/CubemapIBL.cpp, and IrradianceCS,
// from computeSH and preprocessSHForShader of libs/ibl/src/CubemapSH.cpp. Copyright (C) 2015 The Android Open Source
// Project, Apache License 2.0 (http://www.apache.org/licenses/LICENSE-2.0). See third_party/NOTICES.md. Unlike there,
// the samples are not turned at random in each texel, which would be noise, and the harmonics have no window.
#include "Bindless/Bindless.hlsli"
#include "Core_PBR/Brdf.hlsli"
#include "Environment/Environment.hlsli"
#include "Environment/ImportanceSampling.hlsli"

// ShaderTypes/PrefilterConstants.h, where each field is explained: the build fails if their layouts differ.
struct PrefilterConstants
{
    uint outputSize;
    uint sampleCount;
    float roughness;
    float sourceLod;
    uint sourceSize;
    uint sourceTexture;
};
[[vk::push_constant]] PrefilterConstants g_Constants;

[[vk::binding(0, BINDLESS_FIRST_REGULAR_SET)]] [[vk::image_format("rgba16f")]] RWTexture2DArray<float4> g_Output;
[[vk::binding(1, BINDLESS_FIRST_REGULAR_SET)]] TextureCube<float4> g_Source; // Of SpecularCS.
[[vk::binding(1, BINDLESS_FIRST_REGULAR_SET)]] Texture2DArray<float4> g_SourceFaces; // Of DownsampleCS and IrradianceCS.
[[vk::binding(2, BINDLESS_FIRST_REGULAR_SET)]] SamplerState g_Sampler;
[[vk::binding(3, BINDLESS_FIRST_REGULAR_SET)]] RWStructuredBuffer<float4> g_Irradiance;

static const float MAX_HALF = 65504.0;

// Towards a point of a face, not normalized. coordinates: in [-1, 1], from the top left corner. The order and the axes
// of the faces are those of every graphics API.
float3 GetCubeDirection(uint face, float2 coordinates)
{
    const float x = coordinates.x;
    const float y = -coordinates.y;
    switch (face)
    {
    case 0:
        return float3(1.0, y, -x);
    case 1:
        return float3(-1.0, y, x);
    case 2:
        return float3(x, 1.0, -y);
    case 3:
        return float3(x, -1.0, y);
    case 4:
        return float3(x, y, 1.0);
    default:
        return float3(-x, y, -1.0);
    }
}

float2 GetFaceCoordinates(uint2 texel, uint size)
{
    return (texel + 0.5) * (2.0 / size) - 1.0;
}

[numthreads(8, 8, 1)]
void ProjectCS(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= g_Constants.outputSize))
    {
        return;
    }
    const float3 direction = GetCubeDirection(id.z, GetFaceCoordinates(id.xy, g_Constants.outputSize));
    const float3 radiance =
        g_BindlessTextures2D[g_Constants.sourceTexture]
            .SampleLevel(g_Sampler, GetEquirectangularUv(direction), g_Constants.sourceLod)
            .rgb;
    g_Output[id] = float4(clamp(radiance, 0.0, MAX_HALF), 1.0);
}

[numthreads(8, 8, 1)]
void DownsampleCS(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= g_Constants.outputSize))
    {
        return;
    }
    // The view has only the mip that is read.
    const int4 corner = int4(id.xy * 2, id.z, 0);
    const float3 sum = g_SourceFaces.Load(corner).rgb + g_SourceFaces.Load(corner, int2(1, 0)).rgb +
                       g_SourceFaces.Load(corner, int2(0, 1)).rgb + g_SourceFaces.Load(corner, int2(1, 1)).rgb;
    g_Output[id] = float4(sum * 0.25, 1.0);
}

// With N = V = R, so the weight of each sample is NoL: the demonstration is in CubemapIBL.cpp.
[numthreads(8, 8, 1)]
void SpecularCS(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= g_Constants.outputSize))
    {
        return;
    }
    const float3 n = normalize(GetCubeDirection(id.z, GetFaceCoordinates(id.xy, g_Constants.outputSize)));
    if (g_Constants.roughness == 0.0)
    {
        g_Output[id] = float4(g_Source.SampleLevel(g_Sampler, n, 0.0).rgb, 1.0);
        return;
    }

    const float3 up = abs(n.z) < 0.999 ? float3(0.0, 0.0, 1.0) : float3(1.0, 0.0, 0.0);
    const float3 tangent = normalize(cross(up, n));
    const float3 bitangent = cross(n, tangent);
    const float roughness = g_Constants.roughness * g_Constants.roughness;
    // Solid angle of a texel of the source, on average.
    const float texelAngle = 4.0 * BRDF_PI / (6.0 * g_Constants.sourceSize * g_Constants.sourceSize);

    float3 sum = 0.0;
    float weight = 0.0;
    for (uint i = 0; i < g_Constants.sampleCount; ++i)
    {
        const float3 h = SampleGgx(Hammersley(i, g_Constants.sampleCount), roughness);
        const float3 l = float3(2.0 * h.z * h.xy, 2.0 * h.z * h.z - 1.0);
        if (l.z <= 0.0)
        {
            continue;
        }
        // Krivanek and Colbert, "Real-time Shading with Filtered Importance Sampling", EGSR 2008.
        const float density = DistributionGgx(roughness, h.z, float3(h.xy, 0.0)) / 4.0; // Of l, in 1/sr.
        const float sampleAngle = 1.0 / (g_Constants.sampleCount * density);
        const float lod = max(0.5 * log2(sampleAngle / texelAngle) + 1.0, 0.0); // + log4(K), with K = 4.
        const float3 direction = tangent * l.x + bitangent * l.y + n * l.z;
        sum += g_Source.SampleLevel(g_Sampler, direction, lod).rgb * l.z;
        weight += l.z;
    }
    g_Output[id] = float4(sum / weight, 1.0);
}

static const uint IRRADIANCE_THREAD_COUNT = 64;
groupshared float3 g_Sums[IRRADIANCE_THREAD_COUNT][ENVIRONMENT_IRRADIANCE_COEFFICIENT_COUNT];
groupshared float g_SolidAngles[IRRADIANCE_THREAD_COUNT];

// A single group: each thread adds some of the texels, and the first one, what all of them have.
[numthreads(IRRADIANCE_THREAD_COUNT, 1, 1)]
void IrradianceCS(uint thread : SV_GroupIndex)
{
    uint i;
    float3 sums[ENVIRONMENT_IRRADIANCE_COEFFICIENT_COUNT];
    for (i = 0; i < ENVIRONMENT_IRRADIANCE_COEFFICIENT_COUNT; ++i)
    {
        sums[i] = 0.0;
    }
    float solidAngles = 0.0;
    const uint size = g_Constants.sourceSize >> uint(g_Constants.sourceLod);
    for (uint texel = thread; texel < 6 * size * size; texel += IRRADIANCE_THREAD_COUNT)
    {
        const uint3 position = uint3(texel % size, (texel / size) % size, texel / (size * size));
        const float3 direction = GetCubeDirection(position.z, GetFaceCoordinates(position.xy, size));
        // The solid angle, but for a factor that all the texels have.
        const float inverseLength = rsqrt(dot(direction, direction));
        const float solidAngle = inverseLength * inverseLength * inverseLength;
        const float3 s = direction * inverseLength;
        const float3 radiance = g_SourceFaces.Load(int4(position, int(g_Constants.sourceLod))).rgb * solidAngle;
        solidAngles += solidAngle;
        sums[0] += radiance;
        sums[1] += radiance * s.y;
        sums[2] += radiance * s.z;
        sums[3] += radiance * s.x;
        sums[4] += radiance * (s.y * s.x);
        sums[5] += radiance * (s.y * s.z);
        sums[6] += radiance * (3.0 * s.z * s.z - 1.0);
        sums[7] += radiance * (s.z * s.x);
        sums[8] += radiance * (s.x * s.x - s.y * s.y);
    }
    for (i = 0; i < ENVIRONMENT_IRRADIANCE_COEFFICIENT_COUNT; ++i)
    {
        g_Sums[thread][i] = sums[i];
    }
    g_SolidAngles[thread] = solidAngles;
    GroupMemoryBarrierWithGroupSync();
    if (thread != 0)
    {
        return;
    }

    // For each harmonic: the square of its normalization, times what the cosine lobe over pi leaves of its band (1, 2 / 3
    // and 1 / 4), times 4 pi because the sum is divided by the whole sphere.
    static const float FACTORS[ENVIRONMENT_IRRADIANCE_COEFFICIENT_COUNT] = {
        1.0, 2.0, 2.0, 2.0, 15.0 / 4.0, 15.0 / 4.0, 5.0 / 16.0, 15.0 / 4.0, 15.0 / 16.0};
    float sphere = 0.0;
    for (i = 0; i < IRRADIANCE_THREAD_COUNT; ++i)
    {
        sphere += g_SolidAngles[i];
    }
    for (i = 0; i < ENVIRONMENT_IRRADIANCE_COEFFICIENT_COUNT; ++i)
    {
        float3 sum = 0.0;
        for (uint other = 0; other < IRRADIANCE_THREAD_COUNT; ++other)
        {
            sum += g_Sums[other][i];
        }
        g_Irradiance[i] = float4(sum * (FACTORS[i] / sphere), 0.0);
    }
}
