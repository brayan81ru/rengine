// A blur with the size and the shape that the penumbra has on the surface, which does not cross the edges of the surfaces:
// renderer::RayTracedShadows. It runs twice, the second time with a smaller radius, to fill the gaps of the first one.
//
// Source of the idea of a filter whose radius is that of the penumbra: Fernando, "Percentage-Closer Soft Shadows",
// 2005; over the surface and with traced distances, NVIDIA, "SIGMA", Ray Tracing Gems II, 2021.
#include "Common/Octahedral.hlsli"
#include "GBuffer/GeometricNormal.hlsli"
#include "RayTracing/Shadows/RayShadow.hlsli"

[[vk::push_constant]] RayShadowConstants g_Constants;

[[vk::binding(0, 0)]] ConstantBuffer<ViewConstants> g_View;
[[vk::binding(1, 0)]] Texture2D<float2> g_Input; // Of the trace, or the output of the first iteration.
[[vk::binding(2, 0)]] Texture2D<float4> g_Tiles; // Of DilateTiles.hlsl.
[[vk::binding(3, 0)]] Texture2D<float> g_Depth;
[[vk::binding(4, 0)]] Texture2D<float2> g_Normal;
[[vk::binding(5, 0)]] [[vk::image_format("unknown")]] RWTexture2D<float2> g_Output;
// The output. x: visibility. y: how much of what the first blur covered was of the same
// surface, or NOT_FACING.

static const uint MAX_TAPS = 16;
static const uint MIN_TAPS = 8;
static const float SMALL_AREA = 8.0; // Square pixels, of the product of the radii. Below it, MIN_TAPS.
static const float SECOND_RADIUS = 0.5; // Of the first one.
static const float MIN_RADIUS = 1.5; // Pixels.

// Between the centers of the four nearest tiles, so that it does not jump at their borders. Meters.
float GetPenumbraRadius(float2 center)
{
    int2 size;
    g_Tiles.GetDimensions(size.x, size.y);
    const float2 place = center / GROUP_SIZE - 0.5;
    const int2 corner = int2(floor(place));
    const float2 part = place - corner;
    float sum = 0.0;
    float weights = 0.0;
    for (int i = 0; i < 4; ++i)
    {
        const int2 offset = int2(i & 1, i >> 1);
        const float2 tile = g_Tiles.Load(int3(clamp(corner + offset, 0, size - 1), 0)).xy;
        const float2 sides = lerp(1.0 - part, part, float2(offset));
        const float weight = sides.x * sides.y * tile.y;
        sum += tile.x * weight;
        weights += weight;
    }
    return weights > 0.0 ? sum / weights : 0.0;
}

// Where a point next to position, across the light, goes along it to the surface; and how that moves on the screen, in
// pixels.
float2 ProjectAcrossLight(float3 across, float3 position, float3 normal)
{
    const float3 toLight = g_Constants.toLight;
    const float3 along = across - toLight * (dot(across, normal) / max(dot(toLight, normal), MIN_LIGHT_COSINE));
    const float4 clip = mul(g_View.viewProjection, float4(position, 1.0));
    const float4 change = mul(g_View.viewProjection, float4(along, 0.0));
    return (change.xy - clip.xy / clip.w * change.w) / clip.w * float2(0.5, -0.5) * g_View.extent;
}

[numthreads(GROUP_SIZE, GROUP_SIZE, 1)]
void mainCS(uint3 id : SV_DispatchThreadID)
{
    uint2 size;
    g_Output.GetDimensions(size.x, size.y);
    if (any(id.xy >= size))
    {
        return;
    }
    const int2 pixel = int2(id.xy);
    const float2 value = g_Input.Load(int3(pixel, 0));
    const float depth = g_Depth.Load(int3(pixel, 0));
    if (depth == 0.0 || value.y < 0.0)
    {
        g_Output[id.xy] = value;
        return;
    }
    if (uint(g_Tiles.Load(int3(pixel / int(GROUP_SIZE), 0)).z) != TILE_MIXED)
    {
        g_Output[id.xy] = float2(value.x, 1.0); // All those around say the same.
        return;
    }

    const float2 center = float2(pixel) + 0.5;
    // The rays of the pixels are linear on the screen.
    const float4 ray = GetPixelRay(g_View, center);
    const float4 rayX = GetPixelRay(g_View, center + float2(1.0, 0.0)) - ray;
    const float4 rayY = GetPixelRay(g_View, center + float2(0.0, 1.0)) - ray;
    const float3 position = GetPositionOnRay(ray, depth);
    const float3 shadingNormal = DecodeOctahedral(g_Normal.Load(int3(pixel, 0)) * 2.0 - 1.0);
    const float3 normal = GetGeometricNormal(g_View, g_Depth, pixel, depth, position, shadingNormal);
    const float pixelSize = length(position) * g_Constants.coneSpread;

    // The disc across the light is an ellipse on the screen: its axes are those of the matrix whose columns are u and v.
    const float3 toLight = g_Constants.toLight;
    const float3 tangent = normalize(cross(toLight, abs(toLight.y) < 0.99 ? float3(0, 1, 0) : float3(1, 0, 0)));
    const float penumbra = GetPenumbraRadius(center) * BLUR_SCALE;
    const float2 u = ProjectAcrossLight(tangent * penumbra, position, normal);
    const float2 v = ProjectAcrossLight(cross(toLight, tangent) * penumbra, position, normal);
    const float xx = u.x * u.x + v.x * v.x;
    const float yy = u.y * u.y + v.y * v.y;
    const float xy = u.x * u.y + v.x * v.y;
    const float middle = 0.5 * (xx + yy);
    const float apart = sqrt(0.25 * (xx - yy) * (xx - yy) + xy * xy);
    const float angleOfAxis = 0.5 * atan2(2.0 * xy, xx - yy + 1e-12);
    const float2 axis = float2(cos(angleOfAxis), sin(angleOfAxis));
    float2 radii = clamp(sqrt(max(float2(middle + apart, middle - apart), 0.0)), MIN_RADIUS,
                         max(g_Constants.maxFilterRadius, MIN_RADIUS));
    radii *= g_Constants.iteration == 0 ? 1.0 : SECOND_RADIUS;

    const uint taps = radii.x * radii.y < SMALL_AREA ? MIN_TAPS : MAX_TAPS;
    const float rotation = 6.28318530718
        * InterleavedGradientNoise(center + 5.588238 * float(g_Constants.frame % 64 + g_Constants.iteration * 17));

    float sum = value.x;
    float weights = 1.0;
    float covered = 0.0; // Taps on other pixels, and how much of them was of the same surface.
    float found = 0.0;
    for (uint i = 0; i < taps; ++i)
    {
        // Vogel's disk: the taps are spread evenly over its area.
        const float angle = float(i) * 2.39996322973 + rotation;
        const float2 onDisk = sqrt((float(i) + 0.5) / float(taps)) * float2(cos(angle), sin(angle)) * radii;
        const int2 offset = int2(round(onDisk.x * axis + onDisk.y * float2(-axis.y, axis.x)));
        const int2 tap = pixel + offset;
        const float other = any(offset != 0) ? 1.0 : 0.0;
        if (any(tap < 0) || any(tap >= int2(size)))
        {
            continue;
        }
        covered += other;
        const float tapDepth = g_Depth.Load(int3(tap, 0));
        const float2 tapValue = g_Input.Load(int3(tap, 0));
        if (tapDepth == 0.0 || tapValue.y < 0.0)
        {
            continue;
        }
        const float3 tapPosition = GetPositionOnRay(ray + offset.x * rayX + offset.y * rayY, tapDepth);
        const float3 tapNormal = DecodeOctahedral(g_Normal.Load(int3(tap, 0)) * 2.0 - 1.0);
        const float fromPlane = abs(dot(tapPosition - position, normal));
        // The normals only tell apart the faces of a corner: with a normal map, those of a same surface are different.
        const float facing = saturate(dot(tapNormal, shadingNormal));
        const float weight = exp(-fromPlane / (2.0 * pixelSize)) * facing * facing;
        sum += tapValue.x * weight;
        weights += weight;
        found += weight * other;
    }
    g_Output[id.xy] = float2(sum / weights, g_Constants.iteration == 0 ? found / max(covered, 1.0) : value.y);
}
