// How the surface of a pixel is stored in the G-buffer. The table of formats is in renderer::GBuffer:
//
//   baseColor   SRGBA8_UNORM    base color, linear here                  occlusion
//   normal      RG16_UNORM      octahedral normal * 0.5 + 0.5
//   surface     RGBA8_UNORM     roughness    metallic     reflectance   shading model / 255
//   depth       D32             reversed and infinite: 0 where there is no geometry, and there the rest is undefined
//   sceneColor  RGBA16_FLOAT    luminance with the exposure              1
//
// Sources: Pesce, "The Compact G-Buffer"; Lagarde and de Rousiers, "Moving Frostbite to PBR", SIGGRAPH 2014.
#ifndef REALITY_GBUFFER_GBUFFER_HLSLI
#define REALITY_GBUFFER_GBUFFER_HLSLI

#include "Common/Octahedral.hlsli"

struct Surface
{
    float3 baseColor; // Linear.
    float occlusion;
    float3 normal; // Of shading, world space, normalized.
    float roughness; // Perceptual, without a minimum.
    float metallic;
    float reflectance;
};

struct GBufferTargets
{
    float4 baseColor : SV_Target0;
    float2 normal : SV_Target1;
    float4 surface : SV_Target2;
    float4 sceneColor : SV_Target3;
    float4 velocity : SV_Target4; // See GetVelocity in Material/Velocity.hlsli.
};

// Of each of the two that write sceneColor: the emission and what lighting adds. Their sum is at most the largest
// finite 16-bit float, 65504: an infinity would become NaN when it is filtered.
static const float GBUFFER_MAX_LUMINANCE = 32752.0;

// luminance: emitted, with the exposure. shadingModel: MaterialBlockHeader::shadingModel. The formats limit the rest to
// [0, 1].
GBufferTargets EncodeGBuffer(Surface surface, float3 luminance, uint shadingModel)
{
    GBufferTargets targets;
    targets.baseColor = float4(surface.baseColor, surface.occlusion);
    targets.normal = EncodeOctahedral(surface.normal) * 0.5 + 0.5;
    targets.surface = float4(surface.roughness, surface.metallic, surface.reflectance, shadingModel / 255.0);
    targets.sceneColor = float4(min(luminance, GBUFFER_MAX_LUMINANCE), 1.0);
    targets.velocity = 0.0;
    return targets;
}

// What is read from the textures, where the depth is not 0.
Surface DecodeGBuffer(float4 baseColor, float2 normal, float4 surface)
{
    Surface result;
    result.baseColor = baseColor.rgb;
    result.occlusion = baseColor.a;
    result.normal = DecodeOctahedral(normal * 2.0 - 1.0);
    result.roughness = surface.r;
    result.metallic = surface.g;
    result.reflectance = surface.b;
    return result;
}

// surface: what is read from the texture.
uint DecodeShadingModel(float4 surface)
{
    return uint(round(surface.a * 255.0));
}

#endif // REALITY_GBUFFER_GBUFFER_HLSLI
