// Shows a channel of the G-buffer: renderer::DebugViewPass.
#include "Bindless/Bindless.hlsli"
#include "Common/Fullscreen.hlsli"
#include "Common/Srgb.hlsli"
#include "GBuffer/GBuffer.hlsli"

// ShaderTypes/DebugViewConstants.h: the build fails if their layouts differ.
struct DebugViewConstants
{
    uint view;
    uint isOutputSrgb;
};
[[vk::push_constant]] DebugViewConstants g_Constants;

[[vk::binding(0, BINDLESS_FIRST_REGULAR_SET)]] Texture2D<float4> g_BaseColor;
[[vk::binding(1, BINDLESS_FIRST_REGULAR_SET)]] Texture2D<float2> g_Normal;
[[vk::binding(2, BINDLESS_FIRST_REGULAR_SET)]] Texture2D<float4> g_Surface;
[[vk::binding(3, BINDLESS_FIRST_REGULAR_SET)]] Texture2D<float> g_Depth;
[[vk::binding(4, BINDLESS_FIRST_REGULAR_SET)]] Texture2D<float4> g_SceneColor;
[[vk::binding(5, BINDLESS_FIRST_REGULAR_SET)]] Texture2D<float4> g_Velocity;

// The values of renderer::SceneDebugView.
static const uint VIEW_BASE_COLOR = 1;
static const uint VIEW_NORMAL = 2;
static const uint VIEW_ROUGHNESS = 3;
static const uint VIEW_METALLIC = 4;
static const uint VIEW_REFLECTANCE = 5;
static const uint VIEW_OCCLUSION = 6;
static const uint VIEW_EMISSIVE = 7;
static const uint VIEW_DEPTH = 8;
static const uint VIEW_VELOCITY = 20;
static const float VELOCITY_RANGE = 16.0; // Pixels from grey to the ends.

FullscreenVaryings mainVS(uint vertex : SV_VertexID)
{
    return MakeFullscreenVertex(vertex, 0.0);
}

float4 mainPS(FullscreenVaryings input) : SV_Target0
{
    // The nearest texel, because data must not be mixed: the output may have another size.
    uint2 size;
    g_Depth.GetDimensions(size.x, size.y);
    const int3 texel = int3(min(uint2(input.uv * size), size - 1), 0);

    const float depth = g_Depth.Load(texel);
    if (depth == 0.0)
    {
        return float4(0.0, 0.0, 0.0, 1.0);
    }
    const Surface surface = DecodeGBuffer(g_BaseColor.Load(texel), g_Normal.Load(texel), g_Surface.Load(texel));

    float3 value = 0.0;
    bool isColor = false;
    switch (g_Constants.view)
    {
    case VIEW_BASE_COLOR:
        value = surface.baseColor;
        isColor = true;
        break;
    case VIEW_NORMAL:
        value = surface.normal * 0.5 + 0.5;
        break;
    case VIEW_ROUGHNESS:
        value = surface.roughness;
        break;
    case VIEW_METALLIC:
        value = surface.metallic;
        break;
    case VIEW_REFLECTANCE:
        value = surface.reflectance;
        break;
    case VIEW_OCCLUSION:
        value = surface.occlusion;
        break;
    case VIEW_EMISSIVE:
        value = g_SceneColor.Load(texel).rgb;
        isColor = true;
        break;
    case VIEW_DEPTH:
        value = depth;
        break;
    case VIEW_VELOCITY:
        value = float3(0.5 + g_Velocity.Load(texel).xy * float2(size) / (2.0 * VELOCITY_RANGE), 0.5);
        break;
    }

    // Colors end with the curve of sRGB and data without it, whether or not the hardware applies it.
    value = saturate(value);
    if (g_Constants.isOutputSrgb != 0)
    {
        value = isColor ? value : SrgbToLinear(value);
    }
    else
    {
        value = isColor ? LinearToSrgb(value) : value;
    }
    return float4(value, 1.0);
}
