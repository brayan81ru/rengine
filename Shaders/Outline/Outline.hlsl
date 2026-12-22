// The outline of the selection over the output: the last step of renderer::OutlinePass.
//
// Source: Golus, "The Quest for Very Wide Outlines", 2020.
#include "Common/Fullscreen.hlsli"
#include "Common/Srgb.hlsli"
#include "Outline/Seed.hlsli"

// ShaderTypes/OutlineConstants.h, where each field is explained: the build fails if their layouts differ.
struct OutlineConstants
{
    float4 color;
    float4 occludedColor;
    float2 outputToImage;
    float thickness;
    uint isOutputSrgb;
};
[[vk::push_constant]] OutlineConstants g_Constants;

[[vk::binding(0, 0)]] Texture2D<uint2> g_Seeds;
[[vk::binding(1, 0)]] Texture2D<float> g_SceneDepth;
[[vk::binding(2, 0)]] Texture2D<float> g_SelectionDepth;

FullscreenVaryings mainVS(uint vertex : SV_VertexID)
{
    return MakeFullscreenVertex(vertex, 0.0);
}

float4 mainPS(FullscreenVaryings input) : SV_Target0
{
    uint2 size;
    g_Seeds.GetDimensions(size.x, size.y);
    const float2 position = input.position.xy * g_Constants.outputToImage;
    const uint2 texel = min(uint2(position), size - 1);
    const uint2 seed = g_Seeds.Load(int3(texel, 0));
    if (seed.x == SEED_NONE || all(seed == texel))
    {
        return 0.0; // Too far, or inside.
    }

    // Under a pixel it fades, because the nearest pixel out of the silhouette is already at a distance of 1.
    const float distance = length(position - (float2(seed) + 0.5));
    const float opacity = saturate((max(g_Constants.thickness, 1.0) + 0.5 - distance) * 2.0) *
                          min(g_Constants.thickness, 1.0);

    // Depth is reversed. Where nothing hides the selection, both are exactly equal.
    const int3 source = int3(seed, 0);
    const bool isOccluded = g_SceneDepth.Load(source) > g_SelectionDepth.Load(source);
    const float4 color = isOccluded ? g_Constants.occludedColor : g_Constants.color;
    return float4(g_Constants.isOutputSrgb != 0 ? color.rgb : LinearToSrgb(saturate(color.rgb)), color.a * opacity);
}
