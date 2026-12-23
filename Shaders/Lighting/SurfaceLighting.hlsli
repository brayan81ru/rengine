// All the light that reaches a surface, for renderer::LightingPass and renderer::ForwardPass: an opaque surface and a
// translucent one get the same. Before including it, define LIGHTING_SET and LIGHTING_BINDING, the first of the bindings
// of renderer::LightingBindings.
#ifndef REALITY_LIGHTING_SURFACE_LIGHTING_HLSLI
#define REALITY_LIGHTING_SURFACE_LIGHTING_HLSLI

#include "Environment/Environment.hlsli"
#include "ForwardPlus/LightGrid.hlsli"
#include "GBuffer/GBuffer.hlsli"
#include "Lighting/Lighting.hlsli"
#include "Lighting/PunctualLight.hlsli"
#include "Scene/View.hlsli"

[[vk::binding(LIGHTING_BINDING + 0, LIGHTING_SET)]] ConstantBuffer<LightingConstants> g_Lighting;
[[vk::binding(LIGHTING_BINDING + 1, LIGHTING_SET)]] ConstantBuffer<EnvironmentConstants> g_Environment;
[[vk::binding(LIGHTING_BINDING + 2, LIGHTING_SET)]] ConstantBuffer<LightGridConstants> g_LightGrid;
[[vk::binding(LIGHTING_BINDING + 3, LIGHTING_SET)]] Texture2D<float4> g_Dfg;
[[vk::binding(LIGHTING_BINDING + 4, LIGHTING_SET)]] TextureCube<float4> g_EnvironmentSpecular;
[[vk::binding(LIGHTING_BINDING + 5, LIGHTING_SET)]] StructuredBuffer<float4> g_EnvironmentIrradiance;
[[vk::binding(LIGHTING_BINDING + 6, LIGHTING_SET)]] StructuredBuffer<PunctualLightData> g_PunctualLights;
[[vk::binding(LIGHTING_BINDING + 7, LIGHTING_SET)]] StructuredBuffer<uint> g_LightCells;
[[vk::binding(LIGHTING_BINDING + 8, LIGHTING_SET)]] SamplerState g_LinearClamp;

// The luminance towards the camera, with the exposure, without the emission. At most GBUFFER_MAX_LUMINANCE: strong
// highlights do not fit in the target. fragment: the pixel in xy, as SV_Position, and the depth of the surface in z.
// sunVisibility: how much of the light LightingConstants::shadowedDirectionalLight reaches the surface, in [0, 1].
float3 ShadeSurface(ViewConstants view, Surface surface, float3 fragment, float sunVisibility)
{
    const float4 ray = GetPixelRay(view, fragment.xy);
    const float3 v = -normalize(ray.xyz);
    const float3 position = GetPositionOnRay(ray, fragment.z);

    const BrdfParameters brdf =
        MakeBrdfParameters(surface.baseColor, surface.metallic, surface.reflectance, surface.roughness);
    const float NoV = max(dot(surface.normal, v), BRDF_MIN_NOV);
    const float2 dfg = g_Dfg.SampleLevel(g_LinearClamp, float2(NoV, brdf.perceptualRoughness), 0.0).rg;
    const EnergyCompensation energyCompensation = GetEnergyCompensation(brdf, dfg);
    const SpecularReflectance reflectance = MixReflectance(brdf, energyCompensation);

    float3 luminance = 0.0;
    for (uint i = 0; i < min(g_Lighting.directionalLightCount, LIGHTING_MAX_DIRECTIONAL_LIGHTS); ++i)
    {
        const float visibility = i == g_Lighting.shadowedDirectionalLight ? sunVisibility : 1.0;
        luminance += visibility
            * ShadeDirectionalLight(g_Lighting.directionalLights[i], brdf, surface.normal, v, reflectance);
    }

    const uint3 cell = GetLightGridCell(g_LightGrid, uint2(fragment.xy), view.nearPlane / fragment.z);
    const uint firstWord = GetLightGridFirstWord(g_LightGrid, cell);
    for (uint word = 0; word < g_LightGrid.wordsPerCell; ++word)
    {
        uint mask = g_LightCells[firstWord + word];
        while (mask != 0)
        {
            const uint light = word * LIGHT_GRID_LIGHTS_PER_WORD + firstbitlow(mask);
            mask &= mask - 1;
            luminance +=
                ShadePunctualLight(g_PunctualLights[light], position, brdf, surface.normal, v, reflectance);
        }
    }

    // Without environment, the maps may have never been filled.
    if (any(g_Environment.luminance > 0.0))
    {
        luminance += ShadeEnvironment(g_Environment, g_EnvironmentSpecular, g_EnvironmentIrradiance, g_LinearClamp, brdf,
                                      surface.normal, v, NoV, surface.occlusion, dfg, energyCompensation);
    }
    return min(luminance, GBUFFER_MAX_LUMINANCE);
}

#endif // REALITY_LIGHTING_SURFACE_LIGHTING_HLSLI
