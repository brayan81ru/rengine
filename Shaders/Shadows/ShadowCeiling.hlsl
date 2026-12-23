// What is nearest to the light in each tile of a shadow map: renderer::ShadowCeilingPass, where it is explained.
#include "Shadows/ShadowConstants.hlsli"

// ShaderTypes/ShadowCeilingConstants.h: the build fails if their layouts differ.
struct ShadowCeilingConstants
{
    uint2 firstTile;
    float inverseResolution;
};
[[vk::push_constant]] ShadowCeilingConstants g_Constants;

// The views have only the slice that is computed.
[[vk::binding(0, 0)]] Texture2DArray<float> g_ShadowMaps;
[[vk::binding(1, 0)]] SamplerState g_PointClamp;
[[vk::binding(2, 0)]] [[vk::image_format("r32f")]] RWTexture2DArray<float> g_Output;

static const uint GROUP_SIZE = 8; // A group for each tile.
static const uint BLOCK_TEXELS = SHADOW_CEILING_TILE / GROUP_SIZE; // Of the side of what each thread reads.

groupshared uint g_Nearest; // As an integer: positive numbers have the same order.

[numthreads(GROUP_SIZE, GROUP_SIZE, 1)]
void mainCS(uint3 group : SV_GroupID, uint3 local : SV_GroupThreadID, uint index : SV_GroupIndex)
{
    if (index == 0)
    {
        g_Nearest = 0; // Depth is reversed.
    }
    GroupMemoryBarrierWithGroupSync();
    const uint2 tile = g_Constants.firstTile + group.xy;
    const uint2 first = tile * SHADOW_CEILING_TILE + local.xy * BLOCK_TEXELS;
    float4 nearest = 0.0;
    for (uint i = 0; i < BLOCK_TEXELS * BLOCK_TEXELS / 4; ++i)
    {
        // The corner that the four texels share.
        const uint2 corner = first + 2 * uint2(i % (BLOCK_TEXELS / 2), i / (BLOCK_TEXELS / 2)) + 1;
        nearest = max(nearest, g_ShadowMaps.Gather(g_PointClamp, float3(corner * g_Constants.inverseResolution, 0.0)));
    }
    InterlockedMax(g_Nearest, asuint(max(max(nearest.x, nearest.y), max(nearest.z, nearest.w))));
    GroupMemoryBarrierWithGroupSync();
    if (index == 0)
    {
        g_Output[uint3(tile, 0)] = asfloat(g_Nearest);
    }
}
