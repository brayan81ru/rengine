// From the color of the scene, which has the exposure, to the one of the screen: renderer::TonemapPass.
#include "Common/Fullscreen.hlsli"
#include "Common/Noise.hlsli"
#include "Common/Srgb.hlsli"

// ShaderTypes/TonemapConstants.h: the build fails if their layouts differ.
struct TonemapConstants
{
    uint mode;
    uint isOutputSrgb;
    float ditherSize;
};
[[vk::push_constant]] TonemapConstants g_Constants;

[[vk::binding(0, 0)]] Texture2D<float4> g_SceneColor;
[[vk::binding(1, 0)]] SamplerState g_LinearClamp;

// The values of renderer::TonemapMode.
static const uint MODE_PBR_NEUTRAL = 1;

// Khronos PBR Neutral: a color below the start of the compression only loses the reflection of a dielectric, which
// leaves the base color, and the highlights go to white.
//
// Adapted from Google Filament v1.82.0, PBRNeutralToneMapper of filament/src/ToneMapper.cpp. Copyright (C) 2021 The
// Android Open Source Project, Apache License 2.0 (http://www.apache.org/licenses/LICENSE-2.0). See
// third_party/NOTICES.md.
float3 TonemapPbrNeutral(float3 color)
{
    const float startCompression = 0.8 - 0.04;
    const float desaturation = 0.15;

    const float darkest = min(color.r, min(color.g, color.b));
    color -= darkest < 0.08 ? darkest - 6.25 * darkest * darkest : 0.04;

    const float peak = max(color.r, max(color.g, color.b));
    if (peak < startCompression)
    {
        return color;
    }
    const float range = 1.0 - startCompression;
    const float newPeak = 1.0 - range * range / (peak + range - startCompression);
    const float whiteness = 1.0 - 1.0 / (desaturation * (peak - newPeak) + 1.0);
    return lerp(color * (newPeak / peak), newPeak, whiteness);
}

FullscreenVaryings mainVS(uint vertex : SV_VertexID)
{
    return MakeFullscreenVertex(vertex, 0.0);
}

float4 mainPS(FullscreenVaryings input) : SV_Target0
{
    float3 color = g_SceneColor.SampleLevel(g_LinearClamp, input.uv, 0.0).rgb;
    if (g_Constants.mode == MODE_PBR_NEUTRAL)
    {
        color = TonemapPbrNeutral(color);
    }
    color = saturate(color);
    if (g_Constants.ditherSize > 0.0)
    {
        // Half a code up or down before the output rounds it, so a gradient has no steps. The pattern is the same in every
        // frame, so nothing flickers, and in the three channels, so it has no color.
        // Roberts, "Picture Coding Using Pseudo-Random Noise", IRE Transactions on Information Theory, 1962.
        const float offset = (InterleavedGradientNoise(input.position.xy) - 0.5) * g_Constants.ditherSize;
        const float3 code = saturate(LinearToSrgb(color) + offset);
        return float4(g_Constants.isOutputSrgb != 0 ? SrgbToLinear(code) : code, 1.0);
    }
    return float4(g_Constants.isOutputSrgb != 0 ? color : LinearToSrgb(color), 1.0);
}
