// Mixes the filtered visibility with that of the previous frames: renderer::RayTracedShadows. What is kept is limited to
// what this frame has around the pixel, so what has moved leaves no trail.
//
// Source of the limit by the neighborhood: Salvi, "An Excursion in Temporal Supersampling", GDC 2016. Here it is of the
// filtered image: the rays are 0 or 1, so in the middle of a penumbra their deviation allows anything.
#include "RayTracing/Shadows/RayShadow.hlsli"
#include "Scene/View.hlsli"

[[vk::push_constant]] RayShadowConstants g_Constants;

[[vk::binding(0, 0)]] ConstantBuffer<ViewConstants> g_View;
[[vk::binding(1, 0)]] Texture2D<float2> g_Filtered; // Of Filter.hlsl.
[[vk::binding(2, 0)]] Texture2D<float4> g_Tiles; // Of DilateTiles.hlsl.
[[vk::binding(3, 0)]] Texture2D<float> g_Depth;
[[vk::binding(4, 0)]] Texture2D<float4> g_Velocity;
// x: visibility. y: how many frames it has, 0 if it is not one.
[[vk::binding(5, 0)]] Texture2D<float2> g_PreviousHistory;
[[vk::binding(6, 0)]] Texture2D<float> g_PreviousDistance; // Along the view direction, in meters.
[[vk::binding(7, 0)]] [[vk::image_format("unknown")]] RWTexture2D<float2> g_History;
[[vk::binding(8, 0)]] [[vk::image_format("r32f")]] RWTexture2D<float> g_Distance;

static const float DISTANCE_TOLERANCE = 0.02; // Part of the distance, to be the same surface.
static const float CLAMP_MARGIN = 0.03;
// If the blur has found less of the surface than this, the pixel is on something thin: its neighbors say nothing of it, and
// what it has is little more than a ray, 0 or 1. The limit opens, down to none with a third of it.
static const float ENOUGH_SURFACE = 0.5;
// Stricter: what is seen through a gap is not the surface that has the gap.
static const float SURFACE_TOLERANCE = 0.002;
static const float MIN_SURFACE = 4.0; // Of the 9 pixels that are looked at around.
static const float RESTART_DIFFERENCE = 0.25; // Past the limit, for which what is kept is worth nothing.

// How the depth changes from a pixel to the next one along an axis, on the side that is more likely the same surface.
float GetDepthSlope(int2 pixel, int2 axis, int2 size, float depth)
{
    const float before = depth - g_Depth.Load(int3(max(pixel - axis, 0), 0));
    const float after = g_Depth.Load(int3(min(pixel + axis, size - 1), 0)) - depth;
    return abs(before) < abs(after) ? before : after;
}

[numthreads(GROUP_SIZE, GROUP_SIZE, 1)]
void mainCS(uint3 id : SV_DispatchThreadID)
{
    uint2 extent;
    g_History.GetDimensions(extent.x, extent.y);
    if (any(id.xy >= extent))
    {
        return;
    }
    const int2 size = int2(extent);
    const int2 pixel = int2(id.xy);
    const float depth = g_Depth.Load(int3(pixel, 0));
    if (depth == 0.0)
    {
        g_History[id.xy] = float2(1.0, 0.0);
        g_Distance[id.xy] = 0.0;
        return;
    }
    g_Distance[id.xy] = g_View.nearPlane / depth;
    const float2 filtered = g_Filtered.Load(int3(pixel, 0));
    const float current = filtered.x;
    if (filtered.y < 0.0)
    {
        g_History[id.xy] = float2(0.0, 0.0);
        return;
    }
    const float4 velocity = g_Velocity.Load(int3(pixel, 0));
    if (g_Constants.hasHistory == 0 || velocity.z <= 0.0)
    {
        g_History[id.xy] = float2(current, 1.0);
        return;
    }

    const float2 place = (float2(pixel) + 0.5 - g_View.jitter) + velocity.xy * g_View.extent - 0.5;
    const bool isMixed = uint(g_Tiles.Load(int3(pixel / int(GROUP_SIZE), 0)).z) == TILE_MIXED;
    if (!isMixed)
    {
        // Almost all of the image: it was as it is.
        const int2 nearest = int2(round(place));
        const float2 previous =
            all(nearest >= 0) && all(nearest < size) ? g_PreviousHistory.Load(int3(nearest, 0)) : float2(-1.0, 0.0);
        if (abs(previous.x - current) < 0.001)
        {
            g_History[id.xy] = float2(current, min(previous.y + 1.0, g_Constants.maxHistory));
            return;
        }
    }

    // Bilinear over the texels that are of the same surface. Depth is linear on the screen over a plane, so each one has
    // the depth that it should: on a surface seen from the side, the next pixel is much farther.
    const float2 slope =
        float2(GetDepthSlope(pixel, int2(1, 0), size, depth), GetDepthSlope(pixel, int2(0, 1), size, depth));
    const float previousDepth = g_View.nearPlane / velocity.z;
    const int2 corner = int2(floor(place));
    const float2 part = place - corner;
    float2 history = 0.0;
    float weights = 0.0;
    for (int i = 0; i < 4; ++i)
    {
        const int2 offset = int2(i & 1, i >> 1);
        const int2 tap = corner + offset;
        if (any(tap < 0) || any(tap >= size))
        {
            continue;
        }
        const float tapDistance = g_PreviousDistance.Load(int3(tap, 0));
        const float2 tapHistory = g_PreviousHistory.Load(int3(tap, 0));
        const float expected = previousDepth + dot(slope, float2(tap) - place);
        if (tapDistance <= 0.0 || tapHistory.y < 0.5
            || abs(g_View.nearPlane / tapDistance - expected) > DISTANCE_TOLERANCE * previousDepth)
        {
            continue;
        }
        const float2 sides = lerp(1.0 - part, part, float2(offset));
        const float weight = sides.x * sides.y + 1e-4;
        history += tapHistory * weight;
        weights += weight;
    }
    if (weights <= 0.0)
    {
        g_History[id.xy] = float2(current, 1.0);
        return;
    }
    history /= weights;

    // Every other pixel: the blur makes the next ones alike.
    float sum = 0.0;
    float squares = 0.0;
    float count = 0.0;
    float sameSurface = 0.0;
    for (int y = -2; y <= 2; y += 2)
    {
        for (int x = -2; x <= 2; x += 2)
        {
            const int2 neighbor = clamp(pixel + int2(x, y), 0, size - 1);
            if (!isMixed)
            {
                const float expected = depth + dot(slope, float2(neighbor - pixel));
                sameSurface += abs(g_Depth.Load(int3(neighbor, 0)) - expected) <= SURFACE_TOLERANCE * depth ? 1.0 : 0.0;
            }
            const float2 near = g_Filtered.Load(int3(neighbor, 0));
            if (near.y >= 0.0)
            {
                sum += near.x;
                squares += near.x * near.x;
                count += 1.0;
            }
        }
    }
    const float mean = sum / count; // The pixel itself is one of them.
    const float deviation = sqrt(max(squares / count - mean * mean, 0.0));
    // In a tile where every ray said the same nothing has been blurred, so what tells is how much surface there is.
    const float unsure = isMixed ? saturate(1.5 * (1.0 - filtered.y / ENOUGH_SURFACE))
                                 : saturate((MIN_SURFACE - sameSurface) / 2.0);
    const float reach = g_Constants.clampScale * deviation + CLAMP_MARGIN + unsure;
    const float kept = clamp(history.x, min(mean, current) - reach, max(mean, current) + reach);

    // The farther it was from what is possible now, the sooner it is forgotten.
    const float wrong = saturate(abs(history.x - kept) / RESTART_DIFFERENCE);
    const float frames = min(lerp(history.y, 0.0, wrong) + 1.0, g_Constants.maxHistory);
    g_History[id.xy] = float2(lerp(kept, current, 1.0 / frames), frames);
}
