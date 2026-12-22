// Adds the light that reaches the G-buffer to the color of the scene: renderer::LightingPass.
#include "Common/Fullscreen.hlsli"
#include "Environment/Environment.hlsli"
#include "GBuffer/GBuffer.hlsli"
#include "Lighting/Lighting.hlsli"
#include "Scene/View.hlsli"

[[vk::binding(0, 0)]] ConstantBuffer<ViewConstants> g_View;
[[vk::binding(1, 0)]] ConstantBuffer<LightingConstants> g_Lighting;
[[vk::binding(2, 0)]] Texture2D<float4> g_BaseColor;
[[vk::binding(3, 0)]] Texture2D<float2> g_Normal;
[[vk::binding(4, 0)]] Texture2D<float4> g_Surface;
[[vk::binding(5, 0)]] Texture2D<float4> g_Dfg;
[[vk::binding(6, 0)]] SamplerState g_LinearClamp;
[[vk::binding(7, 0)]] ConstantBuffer<EnvironmentConstants> g_Environment;
[[vk::binding(8, 0)]] TextureCube<float4> g_EnvironmentSpecular;
[[vk::binding(9, 0)]] StructuredBuffer<float4> g_EnvironmentIrradiance;

// At infinity, so that the test of depth, Less, rejects the pixels without geometry, whose depth is also 0.
FullscreenVaryings mainVS(uint vertex : SV_VertexID)
{
    return MakeFullscreenVertex(vertex, 0.0);
}

float4 mainPS(FullscreenVaryings input) : SV_Target0
{
    const int3 texel = int3(input.position.xy, 0);
    const Surface surface = DecodeGBuffer(g_BaseColor.Load(texel), g_Normal.Load(texel), g_Surface.Load(texel));

    // The ray of the pixel, for which the depth is not needed: see ViewConstants::inverseViewProjection.
    const float2 ndc = input.position.xy * g_View.inverseExtent * float2(2.0, -2.0) + float2(-1.0, 1.0);
    const float3 v = -normalize(mul(g_View.inverseViewProjection, float4(ndc, 1.0, 1.0)).xyz);

    const BrdfParameters brdf =
        MakeBrdfParameters(surface.baseColor, surface.metallic, surface.reflectance, surface.roughness);
    const float NoV = max(dot(surface.normal, v), BRDF_MIN_NOV);
    const float2 dfg = g_Dfg.SampleLevel(g_LinearClamp, float2(NoV, brdf.perceptualRoughness), 0.0).rg;
    const EnergyCompensation energyCompensation = GetEnergyCompensation(brdf, dfg);
    const SpecularReflectance reflectance = MixReflectance(brdf, energyCompensation);

    float3 luminance = 0.0;
    for (uint i = 0; i < min(g_Lighting.directionalLightCount, LIGHTING_MAX_DIRECTIONAL_LIGHTS); ++i)
    {
        luminance +=
            ShadeDirectionalLight(g_Lighting.directionalLights[i], brdf, surface.normal, v, reflectance);
    }
    // Without environment, the maps may have never been filled.
    if (any(g_Environment.luminance > 0.0))
    {
        luminance += ShadeEnvironment(g_Environment, g_EnvironmentSpecular, g_EnvironmentIrradiance, g_LinearClamp, brdf,
                                      surface.normal, v, NoV, surface.occlusion, dfg, energyCompensation);
    }
    // Strong highlights do not fit in the target. The alpha of the target stays.
    return float4(min(luminance, GBUFFER_MAX_LUMINANCE), 0.0);
}
