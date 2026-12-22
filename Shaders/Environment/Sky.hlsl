// Draws the environment behind the scene: renderer::SkyPass.
#include "Bindless/Bindless.hlsli"
#include "Common/Fullscreen.hlsli"
#include "Environment/Environment.hlsli"
#include "GBuffer/GBuffer.hlsli"
#include "Scene/View.hlsli"

[[vk::binding(0, BINDLESS_FIRST_REGULAR_SET)]] ConstantBuffer<ViewConstants> g_View;
[[vk::binding(1, BINDLESS_FIRST_REGULAR_SET)]] ConstantBuffer<EnvironmentConstants> g_Environment;
[[vk::binding(2, BINDLESS_FIRST_REGULAR_SET)]] SamplerState g_Equirectangular;

// At infinity, where the depth of the pixels without geometry is.
FullscreenVaryings mainVS(uint vertex : SV_VertexID)
{
    return MakeFullscreenVertex(vertex, 0.0);
}

float4 mainPS(FullscreenVaryings input) : SV_Target0
{
    float3 radiance = 1.0;
    if (g_Environment.skyTexture != BINDLESS_INVALID_INDEX)
    {
        // The ray of the pixel: see ViewConstants::inverseViewProjection.
        const float2 ndc = input.position.xy * g_View.inverseExtent * float2(2.0, -2.0) + float2(-1.0, 1.0);
        const float3 ray = normalize(mul(g_View.inverseViewProjection, float4(ndc, 1.0, 1.0)).xyz);
        const float3 direction = ToEnvironmentSpace(g_Environment.rotation, ray);

        // The mip whose texels have the angle between pixels. That one has no jump at the seam, unlike u.
        uint width;
        uint height;
        uint mipCount;
        g_BindlessTextures2D[g_Environment.skyTexture].GetDimensions(0, width, height, mipCount);
        const float pixelAngle = max(length(ddx(direction)), length(ddy(direction)));
        const float lod = max(log2(pixelAngle * height / BRDF_PI), 0.0);
        radiance = g_BindlessTextures2D[g_Environment.skyTexture]
                       .SampleLevel(g_Equirectangular, GetEquirectangularUv(direction), lod)
                       .rgb;
    }
    return float4(clamp(radiance * g_Environment.luminance, 0.0, GBUFFER_MAX_LUMINANCE), 1.0);
}
