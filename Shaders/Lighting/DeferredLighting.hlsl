// Adds the light that reaches the G-buffer to the color of the scene: renderer::LightingPass.
#include "Common/Fullscreen.hlsli"
#include "GBuffer/GBuffer.hlsli"
#include "Scene/View.hlsli"

[[vk::binding(0, 0)]] ConstantBuffer<ViewConstants> g_View;
[[vk::binding(1, 0)]] Texture2D<float4> g_BaseColor;
[[vk::binding(2, 0)]] Texture2D<float2> g_Normal;
[[vk::binding(3, 0)]] Texture2D<float4> g_Surface;
[[vk::binding(4, 0)]] Texture2D<float> g_Depth;

#define LIGHTING_SET 0
#define LIGHTING_BINDING 5
#include "Lighting/SurfaceLighting.hlsli"

// At infinity, so that the test of depth, Less, rejects the pixels without geometry, whose depth is also 0.
FullscreenVaryings mainVS(uint vertex : SV_VertexID)
{
    return MakeFullscreenVertex(vertex, 0.0);
}

float4 mainPS(FullscreenVaryings input) : SV_Target0
{
    const int3 texel = int3(input.position.xy, 0);
    const Surface surface = DecodeGBuffer(g_BaseColor.Load(texel), g_Normal.Load(texel), g_Surface.Load(texel));
    // The alpha of the target stays.
    return float4(ShadeSurface(g_View, surface, float3(input.position.xy, g_Depth.Load(texel))), 0.0);
}
