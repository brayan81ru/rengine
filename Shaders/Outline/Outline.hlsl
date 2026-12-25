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
    uint isSeparating;
    uint reserved0;
    uint reserved1;
    uint reserved2;
};
[[vk::push_constant]] OutlineConstants g_Constants;

[[vk::binding(0, 0)]] Texture2D<uint2> g_Seeds;
[[vk::binding(1, 0)]] Texture2D<float> g_SceneDepth;
[[vk::binding(2, 0)]] Texture2D<float> g_SelectionDepth;
[[vk::binding(4, 0)]] Texture2D<uint2> g_Identity; // Outline/Identity.hlsl.

// Pixels of the line between two selected objects: it searches all of them, so its cost grows with the square.
static const int MAX_INNER_RADIUS = 8; // OutlinePass::kMaxInnerRadius.

// Under a pixel it fades, because the nearest pixel out of the silhouette is already at a distance of 1.
float GetOpacity(float distance)
{
    return saturate((max(g_Constants.thickness, 1.0) + 0.5 - distance) * 2.0) * min(g_Constants.thickness, 1.0);
}

// The line of the object that has the pixel source.
float4 GetLineColor(int2 source, float opacity)
{
    // Depth is reversed. Where nothing hides the selection, both are exactly equal.
    const bool isOccluded = g_SceneDepth.Load(int3(source, 0)) > g_SelectionDepth.Load(int3(source, 0));
    float4 color = isOccluded ? g_Constants.occludedColor : g_Constants.color;
    const uint packed = g_Identity.Load(int3(source, 0)).y;
    if (packed != 0)
    {
        const float4 own = float4((uint4(packed, packed >> 8, packed >> 16, packed >> 24) & 0xFF)) / 255.0;
        color = float4(SrgbToLinear(own.rgb), isOccluded ? own.a * g_Constants.occludedColor.a : own.a);
    }
    return float4(g_Constants.isOutputSrgb != 0 ? color.rgb : LinearToSrgb(saturate(color.rgb)), color.a * opacity);
}

// Inside the selection: the line of another object that is in front of this one.
float4 GetInnerLine(int2 pixel, int2 size)
{
    const uint id = g_Identity.Load(int3(pixel, 0)).x;
    const float depth = g_SelectionDepth.Load(int3(pixel, 0));
    const int radius = min(int(ceil(max(g_Constants.thickness, 1.0))), MAX_INNER_RADIUS);
    int2 nearest = pixel;
    float nearestDistance = 3.4e38; // Squared.
    for (int y = -radius; y <= radius; ++y)
    {
        for (int x = -radius; x <= radius; ++x)
        {
            const int2 neighbor = pixel + int2(x, y);
            const float squared = float(x * x + y * y);
            if (squared >= nearestDistance || any(neighbor < 0) || any(neighbor >= size))
            {
                continue;
            }
            const uint other = g_Identity.Load(int3(neighbor, 0)).x;
            if (other != 0 && other != id && g_SelectionDepth.Load(int3(neighbor, 0)) > depth)
            {
                nearest = neighbor;
                nearestDistance = squared;
            }
        }
    }
    if (all(nearest == pixel))
    {
        return 0.0;
    }
    return GetLineColor(nearest, GetOpacity(sqrt(nearestDistance)));
}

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
    if (seed.x == SEED_NONE)
    {
        return 0.0; // Too far.
    }
    if (all(seed == texel)) // Inside.
    {
        if (g_Constants.isSeparating == 0)
        {
            return 0.0;
        }
        return GetInnerLine(int2(texel), int2(size));
    }

    return GetLineColor(int2(seed), GetOpacity(length(position - (float2(seed) + 0.5))));
}
