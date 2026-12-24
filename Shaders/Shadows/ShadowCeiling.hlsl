// A plane for each tile of a shadow map, and how far its texels are from it: renderer::ShadowCeilingPass, where it is
// explained.
#include "Shadows/ShadowConstants.hlsli"

// ShaderTypes/ShadowCeilingConstants.h: the build fails if their layouts differ.
struct ShadowCeilingConstants
{
    uint2 firstTile;
    float inverseResolution;
};
[[vk::push_constant]] ShadowCeilingConstants g_Constants;

// The views have only the slice that is computed, and each output one level.
[[vk::binding(0, 0)]] Texture2DArray<float> g_ShadowMaps;
[[vk::binding(1, 0)]] SamplerState g_PointClamp;
[[vk::binding(2, 0)]] [[vk::image_format("rgba32f")]] RWTexture2DArray<float4> g_Output0;
[[vk::binding(3, 0)]] [[vk::image_format("rgba32f")]] RWTexture2DArray<float4> g_Output1;
[[vk::binding(4, 0)]] [[vk::image_format("rgba32f")]] RWTexture2DArray<float4> g_Output2;
[[vk::binding(5, 0)]] [[vk::image_format("rgba32f")]] RWTexture2DArray<float4> g_Output3;

static const uint GROUP_SIZE = 8; // A group for each tile of the last level, and a thread for each one of the first level.
static const uint GATHERS_PER_SIDE = SHADOW_CEILING_TILE / 2;
static const uint GATHERS = GATHERS_PER_SIDE * GATHERS_PER_SIDE;

// Of each tile of the level that was computed last, in the order of the first one.
groupshared float4 g_Tiles[GROUP_SIZE * GROUP_SIZE]; // What the output has.
groupshared float g_Means[GROUP_SIZE * GROUP_SIZE];

// The slope of the plane of least squares of side * side texels, from the sum of their depths by their places from the center:
// those are symmetric, so each axis is apart from the other one and from the mean. It is exact for a flat surface.
float2 GetSlope(float2 moments, float side)
{
    return moments * (12.0 / (side * side * (side * side - 1.0)));
}

float2 GetMoments(float2 slope, float side)
{
    return slope * (side * side * (side * side - 1.0) / 12.0);
}

void Write(uint level, uint2 tile, float4 value)
{
    switch (level)
    {
    case 0:
        g_Output0[uint3(tile, 0)] = value;
        break;
    case 1:
        g_Output1[uint3(tile, 0)] = value;
        break;
    case 2:
        g_Output2[uint3(tile, 0)] = value;
        break;
    default:
        g_Output3[uint3(tile, 0)] = value;
        break;
    }
}

[numthreads(GROUP_SIZE, GROUP_SIZE, 1)]
void mainCS(uint3 group : SV_GroupID, uint3 local : SV_GroupThreadID, uint index : SV_GroupIndex)
{
    // The first level, from the texels.
    const uint2 first = (g_Constants.firstTile + group.xy) * GROUP_SIZE + local.xy;
    float4 stored[GATHERS];
    float2 corners[GATHERS]; // The one that the four texels share, from the center of the tile.
    float2 moments = 0.0;
    float sum = 0.0;
    uint i;
    for (i = 0; i < GATHERS; ++i)
    {
        const uint2 corner = 2 * uint2(i % GATHERS_PER_SIDE, i / GATHERS_PER_SIDE) + 1;
        stored[i] = g_ShadowMaps.Gather(
            g_PointClamp, float3((first * SHADOW_CEILING_TILE + corner) * g_Constants.inverseResolution, 0.0));
        corners[i] = float2(corner) - 0.5 * SHADOW_CEILING_TILE;
        // In the order of Gather: (0, 1), (1, 1), (1, 0) and (0, 0).
        moments.x += dot(stored[i], corners[i].x + float4(-0.5, 0.5, 0.5, -0.5));
        moments.y += dot(stored[i], corners[i].y + float4(0.5, 0.5, -0.5, -0.5));
        sum += dot(stored[i], 1.0);
    }
    float2 slope = GetSlope(moments, SHADOW_CEILING_TILE);
    float2 range = float2(-1.0e30, 1.0e30);
    for (i = 0; i < GATHERS; ++i)
    {
        const float4 over = stored[i] - (corners[i].x + float4(-0.5, 0.5, 0.5, -0.5)) * slope.x
            - (corners[i].y + float4(0.5, 0.5, -0.5, -0.5)) * slope.y;
        range.x = max(range.x, max(max(over.x, over.y), max(over.z, over.w)));
        range.y = min(range.y, min(min(over.x, over.y), min(over.z, over.w)));
    }
    g_Tiles[index] = float4(slope, range);
    g_Means[index] = sum / (SHADOW_CEILING_TILE * SHADOW_CEILING_TILE);
    Write(0, first, g_Tiles[index]);

    // Each one of the others, from the four tiles of the one before that it covers. Their texels are between two planes, so
    // the bounds of the new plane are the ones of those: right, and a bit looser than from the texels.
    [unroll]
    for (uint level = 1; level < SHADOW_CEILING_LEVELS; ++level)
    {
        GroupMemoryBarrierWithGroupSync();
        const uint stride = 1u << level;
        const bool isUsed = all((local.xy & (stride - 1)) == 0);
        const float childSide = float(SHADOW_CEILING_TILE << (level - 1));
        float4 result = 0.0;
        float mean = 0.0;
        if (isUsed)
        {
            uint children[4];
            moments = 0.0;
            for (i = 0; i < 4; ++i)
            {
                children[i] = index + ((i & 1u) + (i >> 1u) * GROUP_SIZE) * (stride / 2);
                const float2 center = (float2(i & 1u, i >> 1u) - 0.5) * childSide;
                moments += GetMoments(g_Tiles[children[i]].xy, childSide)
                    + center * (g_Means[children[i]] * childSide * childSide);
                mean += 0.25 * g_Means[children[i]];
            }
            slope = GetSlope(moments, 2.0 * childSide);
            range = float2(-1.0e30, 1.0e30);
            for (i = 0; i < 4; ++i)
            {
                const float4 child = g_Tiles[children[i]];
                const float2 center = (float2(i & 1u, i >> 1u) - 0.5) * childSide;
                const float middle = -dot(slope, center);
                const float spread = dot(abs(child.xy - slope), 0.5 * (childSide - 1.0));
                range = float2(max(range.x, child.z + middle + spread), min(range.y, child.w + middle - spread));
            }
            result = float4(slope, range);
        }
        GroupMemoryBarrierWithGroupSync();
        if (isUsed)
        {
            g_Tiles[index] = result;
            g_Means[index] = mean;
            Write(level, first >> level, result);
        }
    }
}
