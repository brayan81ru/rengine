// The nearest pixel of a silhouette for each pixel of the image: renderer::OutlinePass.
//
// Source: Rong and Tan, "Jump Flooding in GPU with Applications to Voronoi Diagram and Distance Transform", I3D 2006.
#include "Common/Fullscreen.hlsli"
#include "Outline/Seed.hlsli"

// ShaderTypes/JumpFloodConstants.h: the build fails if their layouts differ.
struct JumpFloodConstants
{
    int step;
};
[[vk::push_constant]] JumpFloodConstants g_Constants;

[[vk::binding(0, 0)]] Texture2D<uint2> g_Seeds;

FullscreenVaryings mainVS(uint vertex : SV_VertexID)
{
    return MakeFullscreenVertex(vertex, 0.0);
}

// The start: the stencil test leaves only the silhouette.
uint2 seedPS(FullscreenVaryings input) : SV_Target0
{
    return uint2(input.position.xy);
}

uint2 mainPS(FullscreenVaryings input) : SV_Target0
{
    uint2 size;
    g_Seeds.GetDimensions(size.x, size.y);
    const int2 pixel = int2(input.position.xy);

    uint2 nearest = SEED_NONE;
    float nearestDistance = 3.4e38; // Squared.
    for (int y = -1; y <= 1; ++y)
    {
        for (int x = -1; x <= 1; ++x)
        {
            const int2 neighbor = pixel + int2(x, y) * g_Constants.step;
            if (any(neighbor < 0) || any(neighbor >= int2(size)))
            {
                continue;
            }
            const uint2 seed = g_Seeds.Load(int3(neighbor, 0));
            if (seed.x == SEED_NONE)
            {
                continue;
            }
            const float2 offset = float2(seed) - float2(pixel);
            const float squared = dot(offset, offset);
            if (squared < nearestDistance)
            {
                nearest = seed;
                nearestDistance = squared;
            }
        }
    }
    return nearest;
}
