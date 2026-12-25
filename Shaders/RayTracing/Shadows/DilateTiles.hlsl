// What each tile has within the reach of the blur of its pixels: renderer::RayTracedShadows. Where all of it is lit, or
// all in shadow, there is nothing to filter. Without this the blur would end at the borders of the tiles, which do not
// move with the image.
#include "RayTracing/Shadows/RayShadow.hlsli"

[[vk::push_constant]] RayShadowConstants g_Constants;

[[vk::binding(0, 0)]] Texture2D<float4> g_OwnTiles; // Of Classify.hlsl.
// x: radius of the penumbra, in meters. y: 1 if it is known. z: TILE_ bits.
[[vk::binding(1, 0)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> g_Tiles;

[numthreads(GROUP_SIZE, GROUP_SIZE, 1)]
void mainCS(uint3 id : SV_DispatchThreadID)
{
    uint2 size;
    g_Tiles.GetDimensions(size.x, size.y);
    if (any(id.xy >= size))
    {
        return;
    }
    const float4 own = g_OwnTiles.Load(int3(id.xy, 0));
    uint state = uint(own.z);
    float radius = 0.0;
    float weights = 0.0;
    const int extent = int(ceil(g_Constants.maxFilterRadius / GROUP_SIZE));
    for (int y = -extent; y <= extent; ++y)
    {
        for (int x = -extent; x <= extent; ++x)
        {
            const int2 place = int2(id.xy) + int2(x, y);
            if (any(place < 0) || any(place >= int2(size)))
            {
                continue;
            }
            const float4 tile = g_OwnTiles.Load(int3(place, 0));
            // A penumbra crosses the border between both, whichever of them has the hits.
            const float reach = max(own.w, tile.w);
            const float gap = float(max(max(abs(x), abs(y)) - 1, 0) * int(GROUP_SIZE));
            if (gap > reach)
            {
                continue;
            }
            state |= uint(tile.z);
            const float weight = tile.y * (1.0 - gap / (reach + GROUP_SIZE));
            radius += tile.x * weight;
            weights += weight;
        }
    }
    g_Tiles[id.xy] = float4(weights > 0.0 ? radius / weights : 0.0, weights > 0.0 ? 1.0 : 0.0, float(state), 0.0);
}
