// The test of a box against the pyramid of depth of renderer::HzbPass, for the culling of instances and of clusters.
//
// Sources: Greene, Kass and Miller, "Hierarchical Z-Buffer Visibility", SIGGRAPH 1993; Haar and Aaltonen, "GPU-Driven
// Rendering Pipelines", SIGGRAPH 2015.
#ifndef REALITY_CULLING_HZB_HLSLI
#define REALITY_CULLING_HZB_HLSLI

#include "Culling/Culling.hlsli"

// Of the size of the terms that are added, more than what the additions of this shader and of the vertex shader can lose:
// a box is never farther than the pixels of its object because of the rounding.
static const float HZB_ROUNDING = 1e-6;

// Whether something nearer covers every pixel that the box may have. False if it is not known: the box reaches the near
// plane, or it is out of that depth. viewProjection and depthExtent: those of HzbView.
bool IsHiddenByHzb(Texture2D<float> hzb, float4x4 viewProjection, float2 depthExtent, CullingBounds bounds)
{
    const float4 center = mul(viewProjection, float4(bounds.center, 1.0));
    const float4 axisX = mul(viewProjection, float4(bounds.extents.x, 0.0, 0.0, 0.0));
    const float4 axisY = mul(viewProjection, float4(0.0, bounds.extents.y, 0.0, 0.0));
    const float4 axisZ = mul(viewProjection, float4(0.0, 0.0, bounds.extents.z, 0.0));
    const float4 largest = float4(abs(bounds.center) + bounds.extents, 1.0);
    const float2 rounding =
        HZB_ROUNDING * float2(dot(abs(viewProjection[2]), largest), dot(abs(viewProjection[3]), largest));

    // Depth is reversed: the nearest is the greatest. In front of the camera, those of the box are between those of its
    // corners, and its pixels too.
    float nearest = 0.0;
    float2 low = 3.4e38;
    float2 high = -3.4e38;
    for (uint corner = 0; corner < 8; ++corner)
    {
        const float4 clip = center + ((corner & 1) != 0 ? axisX : -axisX) + ((corner & 2) != 0 ? axisY : -axisY)
            + ((corner & 4) != 0 ? axisZ : -axisZ);
        const float z = clip.z + rounding.x;
        const float w = clip.w - rounding.y;
        // Written so that NaN is not hidden either.
        if (!(w > 0.0 && z < w))
        {
            return false;
        }
        nearest = max(nearest, z / w);
        // NVRHI flips the viewport of Vulkan: +Y is up.
        const float2 pixel = (clip.xy / clip.w * float2(0.5, -0.5) + 0.5) * depthExtent;
        low = min(low, pixel);
        high = max(high, pixel);
    }
    if (!(all(high >= 0.0) && all(low < depthExtent)))
    {
        return false;
    }
    // The pixels that the box touches, although only those whose center is inside are drawn: there is half a pixel left
    // for the rounding.
    const uint2 first = uint2(clamp(low, 0.0, depthExtent - 1.0));
    const uint2 last = uint2(clamp(high, 0.0, depthExtent - 1.0));

    // The most detailed mip where they are at most 2x2 texels. The place of a pixel in the mip m is pixel >> (m + 1).
    const uint2 size = last - first;
    uint level = max(firstbithigh(max(max(size.x, size.y), 1u) * 2 - 1), 1u); // The logarithm, rounded up.
    if (level > 1 && all((last >> (level - 1)) - (first >> (level - 1)) <= 1))
    {
        --level;
    }
    const uint mip = level - 1;

    uint3 dimensions; // Of the mip 0, and how many there are.
    hzb.GetDimensions(0, dimensions.x, dimensions.y, dimensions.z);
    if (mip >= dimensions.z)
    {
        return false;
    }
    const uint2 end = max(dimensions.xy >> mip, 1u) - 1;
    const uint2 a = min(first >> level, end);
    const uint2 b = min(last >> level, end);
    const float farthest = min(min(hzb.Load(int3(a, mip)), hzb.Load(int3(b.x, a.y, mip))),
                               min(hzb.Load(int3(a.x, b.y, mip)), hzb.Load(int3(b, mip))));
    return nearest < farthest;
}

#endif // REALITY_CULLING_HZB_HLSLI
