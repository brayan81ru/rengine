// How much of the Sun each pixel of the G-buffer sees: renderer::ShadowMaskPass.
#include "Common/Fullscreen.hlsli"
#include "GBuffer/GBuffer.hlsli"
#include "GBuffer/GeometricNormal.hlsli"
#include "Scene/View.hlsli"
#include "Shadows/CascadedShadows.hlsli"

[[vk::binding(0, 0)]] ConstantBuffer<ViewConstants> g_View;
[[vk::binding(1, 0)]] ConstantBuffer<ShadowConstants> g_Shadows;
[[vk::binding(2, 0)]] Texture2D<float2> g_Normal;
[[vk::binding(3, 0)]] Texture2D<float> g_Depth;
[[vk::binding(4, 0)]] Texture2DArray<float> g_FixedShadowMaps;
[[vk::binding(5, 0)]] SamplerState g_PointClamp;
[[vk::binding(6, 0)]] Texture2DArray<float4> g_ShadowCeilings;
[[vk::binding(7, 0)]] Texture2DArray<float> g_ComposedShadowMaps;

// At infinity, so that the test of depth, Less, rejects the sky.
FullscreenVaryings mainVS(uint vertex : SV_VertexID)
{
    return MakeFullscreenVertex(vertex, 0.0);
}

float mainPS(FullscreenVaryings input) : SV_Target0
{
    const int2 pixel = int2(input.position.xy);
    const float depth = g_Depth.Load(int3(pixel, 0));
    const float3 position = GetPositionOnRay(GetPixelRay(g_View, input.position.xy), depth);
    const float3 shadingNormal = DecodeOctahedral(g_Normal.Load(int3(pixel, 0)) * 2.0 - 1.0);
    // The shading gives nothing of the light there, whatever the map says.
    if (dot(shadingNormal, g_Shadows.toLight) <= 0.0)
    {
        return 0.0;
    }
    const float3 normal = GetGeometricNormal(g_View, g_Depth, pixel, depth, position, shadingNormal);
    return GetSunVisibility(g_Shadows, MakeShadowMapPair(g_Shadows, g_FixedShadowMaps, g_ComposedShadowMaps),
                            g_ShadowCeilings, g_PointClamp, position, normal, shadingNormal);
}
