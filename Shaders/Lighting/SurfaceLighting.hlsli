// All the light that reaches a surface, for renderer::LightingPass and renderer::ForwardPass: an opaque surface and a
// translucent one get the same. Before including it, define LIGHTING_SET and LIGHTING_BINDING, the first of the bindings
// of renderer::LightingBindings. And LIGHTING_DEPTH, the depth of the G-buffer, if the normal of the triangles has to come
// from it.
#ifndef REALITY_LIGHTING_SURFACE_LIGHTING_HLSLI
#define REALITY_LIGHTING_SURFACE_LIGHTING_HLSLI

#include "Environment/Environment.hlsli"
#include "ForwardPlus/LightGrid.hlsli"
#include "GBuffer/GBuffer.hlsli"
#include "Lighting/Lighting.hlsli"
#include "Lighting/PunctualLight.hlsli"
#include "Scene/View.hlsli"
#include "Shadows/LocalShadows.hlsli"
#ifdef LIGHTING_DEPTH
#include "GBuffer/GeometricNormal.hlsli"
#endif

[[vk::binding(LIGHTING_BINDING + 0, LIGHTING_SET)]] ConstantBuffer<LightingConstants> g_Lighting;
[[vk::binding(LIGHTING_BINDING + 1, LIGHTING_SET)]] ConstantBuffer<EnvironmentConstants> g_Environment;
[[vk::binding(LIGHTING_BINDING + 2, LIGHTING_SET)]] ConstantBuffer<LightGridConstants> g_LightGrid;
[[vk::binding(LIGHTING_BINDING + 3, LIGHTING_SET)]] Texture2D<float4> g_Dfg;
[[vk::binding(LIGHTING_BINDING + 4, LIGHTING_SET)]] TextureCube<float4> g_EnvironmentSpecular;
[[vk::binding(LIGHTING_BINDING + 5, LIGHTING_SET)]] StructuredBuffer<float4> g_EnvironmentIrradiance;
[[vk::binding(LIGHTING_BINDING + 6, LIGHTING_SET)]] StructuredBuffer<PunctualLightData> g_PunctualLights;
[[vk::binding(LIGHTING_BINDING + 7, LIGHTING_SET)]] StructuredBuffer<uint> g_LightCells;
[[vk::binding(LIGHTING_BINDING + 8, LIGHTING_SET)]] SamplerState g_LinearClamp;
[[vk::binding(LIGHTING_BINDING + 9, LIGHTING_SET)]] ConstantBuffer<ShadowConstants> g_Shadows;
[[vk::binding(LIGHTING_BINDING + 10, LIGHTING_SET)]] Texture2DArray<float> g_ShadowAtlas;
[[vk::binding(LIGHTING_BINDING + 11, LIGHTING_SET)]] Texture2DArray<float4> g_ShadowAtlasCeilings;
[[vk::binding(LIGHTING_BINDING + 12, LIGHTING_SET)]] StructuredBuffer<LocalShadowData> g_LocalShadows;
[[vk::binding(LIGHTING_BINDING + 13, LIGHTING_SET)]] StructuredBuffer<LocalShadowFaceData> g_LocalShadowFaces;
[[vk::binding(LIGHTING_BINDING + 14, LIGHTING_SET)]] SamplerState g_PointClamp;

// For ShadowConstants::localMinContribution: under it, the fraction is of this one. With the exposure, white is 1, and an error
// of 1 / 256 of it is less than the first step of an image of 8 bits, which is 1 / 3295.
static const float SHADOW_MIN_LUMINANCE = 1.0 / 16.0;

// The luminance towards the camera, with the exposure, without the emission. At most GBUFFER_MAX_LUMINANCE: strong
// highlights do not fit in the target. fragment: the pixel in xy, as SV_Position, and the depth of the surface in z.
// sunVisibility: how much of the light LightingConstants::shadowedDirectionalLight reaches the surface, in [0, 1].
// geometricNormal: of the side of the triangle that is seen, for the shadows of the other lights. Not used with
// LIGHTING_DEPTH, which computes it only where some of them has a shadow.
float3 ShadeSurface(ViewConstants view, Surface surface, float3 fragment, float sunVisibility, float3 geometricNormal)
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

    // Without environment, the maps may have never been filled.
    if (any(g_Environment.luminance > 0.0))
    {
        luminance += ShadeEnvironment(g_Environment, g_EnvironmentSpecular, g_EnvironmentIrradiance, g_LinearClamp, brdf,
                                      surface.normal, v, NoV, surface.occlusion, dfg, energyCompensation);
    }

    const uint3 cell = GetLightGridCell(g_LightGrid, uint2(fragment.xy), view.nearPlane / fragment.z);
    const uint firstWord = GetLightGridFirstWord(g_LightGrid, cell);
#ifdef LIGHTING_DEPTH
    bool hasGeometricNormal = false;
#endif
    for (uint word = 0; word < g_LightGrid.wordsPerCell; ++word)
    {
        uint mask = g_LightCells[firstWord + word];
        while (mask != 0)
        {
            const PunctualLightData light =
                g_PunctualLights[word * LIGHT_GRID_LIGHTS_PER_WORD + firstbitlow(mask)];
            mask &= mask - 1;
            const PunctualIncidence incidence = GetPunctualIncidence(light, position, surface.normal);
            if (incidence.attenuation <= 0.0)
            {
                continue;
            }
            float3 added = ShadePunctualLight(light, incidence, brdf, surface.normal, v, reflectance);
            // The most expensive part of a light: only where it can be seen. All of the light that is known is already here.
            const float3 share = added / max(luminance, SHADOW_MIN_LUMINANCE);
            const float importance =
                saturate(2.0 * max(share.r, max(share.g, share.b)) / max(g_Shadows.localMinContribution, 1.0e-9) - 1.0);
            if (light.shadow != PUNCTUAL_LIGHT_NO_SHADOW && importance > 0.0)
            {
#ifdef LIGHTING_DEPTH
                if (!hasGeometricNormal)
                {
                    geometricNormal =
                        GetGeometricNormal(view, LIGHTING_DEPTH, int2(fragment.xy), fragment.z, position, surface.normal);
                    hasGeometricNormal = true;
                }
#endif
                const float visibility =
                    GetPunctualVisibility(g_Shadows, g_ShadowAtlas, g_ShadowAtlasCeilings, g_LocalShadows,
                                          g_LocalShadowFaces, g_PointClamp, light.shadow, position, geometricNormal,
                                          surface.normal);
                added *= lerp(1.0, visibility, importance);
            }
            luminance += added;
        }
    }

    return min(luminance, GBUFFER_MAX_LUMINANCE);
}

#endif // REALITY_LIGHTING_SURFACE_LIGHTING_HLSLI
