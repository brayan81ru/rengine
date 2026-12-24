// The shader base Core_PBR: core::CoreMaterialShaders describes the same surface, with the same defaults. The BRDF is the
// standard model of Filament, see renderer::LightingPass and Core_PBR/Brdf.hlsli.
#ifndef REALITY_CORE_PBR_SHADER_BASE_HLSLI
#define REALITY_CORE_PBR_SHADER_BASE_HLSLI

#include "GBuffer/GBuffer.hlsli"
#include "Material/MaterialInput.hlsli"

// Only forwardPS uses them.
#define LIGHTING_SET SCENE_PASS_SET
#define LIGHTING_BINDING 16
#include "Lighting/SurfaceLighting.hlsli"
#include "Shadows/CascadedShadows.hlsli"

// After those of renderer::LightingBindings, see renderer::ForwardPass.
[[vk::binding(31, SCENE_PASS_SET)]] Texture2DArray<float> g_FixedShadowMaps;
[[vk::binding(32, SCENE_PASS_SET)]] Texture2DArray<float> g_ComposedShadowMaps;
[[vk::binding(33, SCENE_PASS_SET)]] Texture2DArray<float4> g_ShadowCeilings;

struct MaterialSurface
{
    float3 baseColor; // Linear.
    float opacity;
    float3 normal; // Tangent space, +Y up. It does not need to be normalized.
    float roughness; // Perceptual.
    float metallic;
    float reflectance; // F0 of dielectrics: 0.16 * reflectance^2.
    float occlusion; // Of the environment. 1: none.
    float3 emission; // cd/m2, without the exposure.
};

MaterialSurface MakeDefaultMaterialSurface()
{
    MaterialSurface surface;
    surface.baseColor = 0.5;
    surface.opacity = 1.0;
    surface.normal = float3(0.0, 0.0, 1.0);
    surface.roughness = 0.5;
    surface.metallic = 0.0;
    surface.reflectance = 0.5;
    surface.occlusion = 1.0;
    surface.emission = 0.0;
    return surface;
}

// In the ranges that the G-buffer can store, so that it is the same with it and without it.
Surface GetShadedSurface(MaterialInput input, MaterialBlockHeader header, MaterialSurface surface)
{
    Surface shaded;
    shaded.baseColor = saturate(surface.baseColor);
    shaded.occlusion = saturate(surface.occlusion);
    shaded.normal = GetWorldNormal(input, header, surface.normal);
    shaded.roughness = saturate(surface.roughness);
    shaded.metallic = saturate(surface.metallic);
    shaded.reflectance = saturate(surface.reflectance);
    return shaded;
}

GBufferTargets EncodeMaterialSurface(MaterialInput input, MaterialBlockHeader header, MaterialSurface surface)
{
    return EncodeGBuffer(GetShadedSurface(input, header, surface), surface.emission * g_View.exposure,
                         header.shadingModel);
}

// What is not in the G-buffer has no mask of the shadows: it reads the maps.
float3 ShadeMaterialSurface(MaterialInput input, MaterialBlockHeader header, MaterialSurface surface)
{
    const Surface shaded = GetShadedSurface(input, header, surface);
    const float3 geometricNormal = GetGeometricNormal(input);
    const float sunVisibility =
        GetSunVisibility(g_Shadows, MakeShadowMapPair(g_Shadows, g_FixedShadowMaps, g_ComposedShadowMaps),
                         g_ShadowCeilings, g_PointClamp, input.position, geometricNormal, shaded.normal);
    return min(surface.emission * g_View.exposure, GBUFFER_MAX_LUMINANCE) +
           ShadeSurface(g_View, shaded, input.fragment, sunVisibility, geometricNormal);
}

#endif // REALITY_CORE_PBR_SHADER_BASE_HLSLI
