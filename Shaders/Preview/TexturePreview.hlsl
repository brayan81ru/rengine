// A texture of the assets as the texture editor shows it: renderer::TexturePreviewPass.
#include "Common/Fullscreen.hlsli"
#include "Common/Srgb.hlsli"

// ShaderTypes/TexturePreviewConstants.h, where each field is explained: the build fails if their layouts differ.
struct TexturePreviewConstants
{
    float2 origin;
    float2 inverseSize;
    float3 background;
    float exposure;
    uint channel;
    uint isColor;
    uint isTiled;
    uint isOutputSrgb;
};
[[vk::push_constant]] TexturePreviewConstants g_Constants;

[[vk::binding(0, 0)]] Texture2D<float4> g_Texture; // Only the mip that is shown.
[[vk::binding(1, 0)]] SamplerState g_Sampler;

// The values of renderer::TexturePreviewChannel. The single channels are in order.
static const uint CHANNEL_RGBA = 1;
static const uint CHANNEL_RED = 2;
static const uint CHANNEL_ALPHA = 5;
static const uint CHANNEL_NORMAL = 6;

// Below what is transparent: squares of this size, which move with the texture, in two linear greys.
static const float CHECKER_PIXELS = 8.0;
static const float CHECKER_DARK = 0.13;
static const float CHECKER_LIGHT = 0.23;

// What a light of this value looks like, or a datum shown as the code that is stored. The result is linear.
float3 ToDisplay(float3 value, bool isColor)
{
    value = saturate(value);
    return isColor ? value : SrgbToLinear(value);
}

float3 GetTextureColor(float2 fromOrigin)
{
    const float4 texel = g_Texture.SampleLevel(g_Sampler, fromOrigin * g_Constants.inverseSize, 0.0);
    if (g_Constants.channel == CHANNEL_NORMAL)
    {
        // As Core_PBR reads its normal maps.
        const float2 xy = texel.xy * 2.0 - 1.0;
        const float3 normal = float3(xy, sqrt(saturate(1.0 - dot(xy, xy))));
        return ToDisplay(normal * 0.5 + 0.5, false);
    }
    if (g_Constants.channel == CHANNEL_ALPHA)
    {
        return ToDisplay(texel.aaa, false); // Never a color, also in sRGB and HDR textures.
    }
    const bool isSingle = g_Constants.channel >= CHANNEL_RED;
    const float3 value = isSingle ? texel[g_Constants.channel - CHANNEL_RED].xxx : texel.rgb;
    const float3 color = ToDisplay(value * g_Constants.exposure, g_Constants.isColor != 0);
    if (g_Constants.channel != CHANNEL_RGBA)
    {
        return color;
    }
    const int2 square = int2(floor(fromOrigin / CHECKER_PIXELS));
    const float checker = ((square.x + square.y) & 1) != 0 ? CHECKER_LIGHT : CHECKER_DARK;
    return lerp(checker.xxx, color, saturate(texel.a));
}

FullscreenVaryings mainVS(uint vertex : SV_VertexID)
{
    return MakeFullscreenVertex(vertex, 0.0);
}

float4 mainPS(FullscreenVaryings input) : SV_Target0
{
    const float2 fromOrigin = input.position.xy - g_Constants.origin;
    const float2 uv = fromOrigin * g_Constants.inverseSize;
    const bool isInside = g_Constants.isTiled != 0 || (all(uv >= 0.0) && all(uv < 1.0));
    const float3 color = isInside ? GetTextureColor(fromOrigin) : saturate(g_Constants.background);
    return float4(g_Constants.isOutputSrgb != 0 ? color : LinearToSrgb(color), 1.0);
}
