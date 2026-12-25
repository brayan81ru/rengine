// What each tile of the trace has: renderer::RayTracedShadows. DilateTiles.hlsl mixes it with that of its neighbors.
#include "Common/Octahedral.hlsli"
#include "RayTracing/Shadows/RayShadow.hlsli"

[[vk::push_constant]] RayShadowConstants g_Constants;

[[vk::binding(0, 0)]] Texture2D<float2> g_Trace;
[[vk::binding(1, 0)]] Texture2D<float> g_Depth;
[[vk::binding(2, 0)]] Texture2D<float2> g_Normal;
// x: mean radius of the penumbra of the hits, in meters. y: part of the pixels that know it. z: TILE_ bits. w: up to
// where the blur of a pixel may reach, in pixels.
[[vk::binding(3, 0)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> g_Tiles;

groupshared uint s_Radius;
groupshared uint s_Count;
groupshared uint s_State;
groupshared uint s_Reach;

static const float RADIUS_STEPS = 4096.0; // Of a meter, as integers.
static const float MAX_RADIUS = 1000.0; // Meters. The sum of a tile fits in 32 bits.
static const float REACH_STEPS = 16.0;

[numthreads(GROUP_SIZE, GROUP_SIZE, 1)]
void mainCS(uint3 group : SV_GroupID, uint3 thread : SV_GroupThreadID, uint index : SV_GroupIndex)
{
    if (index == 0)
    {
        s_Radius = 0;
        s_Count = 0;
        s_State = 0;
        s_Reach = 0;
    }
    GroupMemoryBarrierWithGroupSync();
    uint2 size;
    g_Depth.GetDimensions(size.x, size.y);
    const uint2 pixel = group.xy * GROUP_SIZE + thread.xy;
    const float depth = all(pixel < size) ? g_Depth.Load(int3(pixel, 0)) : 0.0;
    const float2 value = depth != 0.0 ? g_Trace.Load(int3(pixel, 0)) : float2(0.0, NOT_FACING);
    if (value.y >= 0.0)
    {
        InterlockedOr(s_State, value.x > 0.0 ? TILE_LIT : TILE_IN_SHADOW);
        if (value.y > 0.0)
        {
            // How long the penumbra is on the surface, as if it were seen from the front: at most it is that.
            const float3 normal = DecodeOctahedral(g_Normal.Load(int3(pixel, 0)) * 2.0 - 1.0);
            const float length = value.y * BLUR_SCALE / max(dot(normal, g_Constants.toLight), MIN_LIGHT_COSINE);
            const float pixels = length * depth / (g_Constants.nearPlane * g_Constants.coneSpread);
            InterlockedAdd(s_Radius, uint(min(value.y, MAX_RADIUS) * RADIUS_STEPS));
            InterlockedAdd(s_Count, 1);
            InterlockedMax(s_Reach, uint(ceil(min(pixels, g_Constants.maxFilterRadius) * REACH_STEPS)));
        }
    }
    GroupMemoryBarrierWithGroupSync();
    if (index == 0)
    {
        g_Tiles[group.xy] = float4(float(s_Radius) / (RADIUS_STEPS * max(float(s_Count), 1.0)),
                                   float(s_Count) / (GROUP_SIZE * GROUP_SIZE), float(s_State),
                                   float(s_Reach) / REACH_STEPS);
    }
}
