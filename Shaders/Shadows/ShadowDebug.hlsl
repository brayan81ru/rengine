// The views of the shadows of the Sun: renderer::ShadowDebugPass. With the functions that the image uses.
#include "Common/Fullscreen.hlsli"
#include "Common/Srgb.hlsli"
#include "GBuffer/GBuffer.hlsli"
#include "GBuffer/GeometricNormal.hlsli"
#include "Scene/View.hlsli"
#include "Shadows/CascadedShadows.hlsli"

// ShaderTypes/DebugViewConstants.h: the build fails if their layouts differ.
struct DebugViewConstants
{
    uint view;
    uint isOutputSrgb;
};
[[vk::push_constant]] DebugViewConstants g_Constants;

[[vk::binding(0, 0)]] ConstantBuffer<ViewConstants> g_View;
[[vk::binding(1, 0)]] ConstantBuffer<ShadowConstants> g_Shadows;
[[vk::binding(2, 0)]] Texture2D<float4> g_BaseColor;
[[vk::binding(3, 0)]] Texture2D<float> g_Depth;
[[vk::binding(4, 0)]] Texture2D<float> g_Mask;
[[vk::binding(5, 0)]] Texture2D<float2> g_Normal;
[[vk::binding(6, 0)]] Texture2DArray<float> g_FixedShadowMaps;
[[vk::binding(7, 0)]] SamplerState g_PointClamp;
[[vk::binding(8, 0)]] Texture2DArray<float4> g_ShadowCeilings;
[[vk::binding(9, 0)]] Texture2DArray<float> g_ComposedShadowMaps;

// The values of renderer::SceneDebugView.
static const uint VIEW_CASCADES = 9;
static const uint VIEW_TEXELS = 10;
static const uint VIEW_PENUMBRA = 11;
static const uint VIEW_VISIBILITY = 12;

static const float3 NO_SHADOW_COLOR = 0.5;
static const float3 CASCADE_COLORS[SHADOW_MAX_CASCADES] = {float3(1.0, 0.1, 0.1), float3(0.1, 1.0, 0.1),
                                                           float3(0.15, 0.3, 1.0), float3(1.0, 0.9, 0.1)};

FullscreenVaryings mainVS(uint vertex : SV_VertexID)
{
    return MakeFullscreenVertex(vertex, 0.0);
}

float3 GetCascadeColor(uint index)
{
    return index < g_Shadows.cascadeCount ? CASCADE_COLORS[min(index, SHADOW_MAX_CASCADES - 1)] : NO_SHADOW_COLOR;
}

// A chessboard, whose squares are the texels. The maps move an even number of them, so it is fixed to the world.
float GetChessboard(uint index, float3 lightPosition)
{
    if (index >= g_Shadows.cascadeCount)
    {
        return 0.5;
    }
    const float2 texel = floor(GetShadowTexel(g_Shadows, g_Shadows.cascades[index], lightPosition));
    return frac((texel.x + texel.y) * 0.5) != 0.0 ? 1.0 : 0.25;
}

// From blue to red, the radius of the penumbra in its map: white if MaxRadius limits it, and black if MinRadius does.
float3 GetPenumbraColor(float radius)
{
    if (radius >= g_Shadows.maxRadius)
    {
        return 1.0;
    }
    const float place = saturate(radius / g_Shadows.maxRadius);
    return radius <= g_Shadows.minRadius
        ? 0.0
        : saturate(float3(2.0 * place - 0.5, 1.0 - abs(2.0 * place - 1.0), 1.0 - 2.0 * place));
}

float4 mainPS(FullscreenVaryings input) : SV_Target0
{
    // The nearest texel: the output may have another size.
    const float2 size = g_View.extent;
    const int3 texel = int3(min(uint2(input.uv * size), uint2(size) - 1), 0);
    const float depth = g_Depth.Load(texel);
    if (depth == 0.0)
    {
        return float4(0.0, 0.0, 0.0, 1.0);
    }
    const float3 position = GetPositionOnRay(GetPixelRay(g_View, texel.xy + 0.5), depth);
    const float3 lightPosition = ToLightSpace(g_Shadows, position);
    const CascadeChoice choice = ChooseCascade(g_Shadows, length(position));
    const float3 base = 0.25 + 0.75 * g_BaseColor.Load(texel).rgb;
    const float visibility = g_Mask.Load(texel);

    float3 value = 0.0;
    bool isColor = true;
    switch (g_Constants.view)
    {
    case VIEW_CASCADES:
        value = base * (0.5 + 0.5 * visibility)
            * lerp(GetCascadeColor(choice.index), GetCascadeColor(choice.index + 1), choice.blend);
        break;
    case VIEW_TEXELS:
        value = base
            * lerp(GetChessboard(choice.index, lightPosition), GetChessboard(choice.index + 1, lightPosition),
                   choice.blend)
            * GetCascadeColor(choice.index);
        break;
    case VIEW_PENUMBRA:
    {
        const float3 shadingNormal = DecodeOctahedral(g_Normal.Load(texel) * 2.0 - 1.0);
        const float3 normal = GetGeometricNormal(g_View, g_Depth, texel.xy, depth, position, shadingNormal);
        const float radius =
            GetSunShadow(g_Shadows, MakeShadowMapPair(g_Shadows, g_FixedShadowMaps, g_ComposedShadowMaps),
                         g_ShadowCeilings, g_PointClamp, position, normal, shadingNormal)
                .penumbra;
        // Only PCSS has it: with the other filters, black where there is shadow.
        value = radius > 0.0 && visibility < 1.0 ? base * GetPenumbraColor(radius) : base * 0.25 * visibility;
        break;
    }
    case VIEW_VISIBILITY:
        value = visibility;
        isColor = false;
        break;
    }

    // As in GBuffer/DebugView.hlsl.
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
