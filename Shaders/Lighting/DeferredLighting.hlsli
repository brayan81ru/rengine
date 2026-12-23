// What every pixel shader that lights the G-buffer shares: renderer::LightingPass, which draws once for each shading
// model. The one of a shader base, core::ShaderBaseDesc::m_lightingShader, includes this and has an entry point mainPS
// that returns the light that it adds in rgb, with the exposure, and 0 in alpha.
#ifndef REALITY_LIGHTING_DEFERRED_LIGHTING_HLSLI
#define REALITY_LIGHTING_DEFERRED_LIGHTING_HLSLI

#include "Common/Fullscreen.hlsli"
#include "GBuffer/GBuffer.hlsli"
#include "Scene/View.hlsli"

// ShaderTypes/LightingPassConstants.h: the build fails if their layouts differ.
struct LightingPassConstants
{
    uint shadingModel; // The only one that this draw lights.
};

[[vk::binding(0, 0)]] ConstantBuffer<ViewConstants> g_View;
[[vk::binding(1, 0)]] Texture2D<float4> g_BaseColor;
[[vk::binding(2, 0)]] Texture2D<float2> g_Normal;
[[vk::binding(3, 0)]] Texture2D<float4> g_Surface;
[[vk::binding(4, 0)]] Texture2D<float> g_Depth;
[[vk::push_constant]] LightingPassConstants g_Pass;

#define LIGHTING_SET 0
#define LIGHTING_BINDING 5
#define LIGHTING_DEPTH g_Depth
#include "Lighting/SurfaceLighting.hlsli"

// Of renderer::ShadowMaskPass, after those of renderer::LightingBindings.
[[vk::binding(20, 0)]] Texture2D<float> g_SunVisibility;

struct LitPixel
{
    Surface surface;
    float3 fragment; // The pixel in xy, as SV_Position, and its depth in z.
    float sunVisibility; // For ShadeSurface.
};

// Discards the pixel if it is of another shading model.
LitPixel LoadLitPixel(FullscreenVaryings input)
{
    const int3 texel = int3(input.position.xy, 0);
    const float4 surface = g_Surface.Load(texel);
    if (DecodeShadingModel(surface) != g_Pass.shadingModel)
    {
        discard;
    }
    LitPixel pixel;
    pixel.surface = DecodeGBuffer(g_BaseColor.Load(texel), g_Normal.Load(texel), surface);
    pixel.fragment = float3(input.position.xy, g_Depth.Load(texel));
    pixel.sunVisibility = g_SunVisibility.Load(texel);
    return pixel;
}

#endif // REALITY_LIGHTING_DEFERRED_LIGHTING_HLSLI
