// Reads one shadow map. It knows nothing of cascades: the shadows of every light can use it. Depth is reversed: the
// greatest is the nearest to the light.
#ifndef REALITY_SHADOWS_SHADOW_FILTER_HLSLI
#define REALITY_SHADOWS_SHADOW_FILTER_HLSLI

// The surface that receives the shadow, as its map sees it: a plane that goes through a point.
struct ShadowPlane
{
    float2 texel; // The center of the texel (i, j) is at (i + 0.5, j + 0.5).
    float depth; // Of the map, there.
    float2 slope; // How much that depth changes for each texel.
};

// The fraction of the four texels around the point that see the light, with bilinear weights, so it is continuous. offset:
// texels from the point of the plane.
//
// Each texel is compared with the depth of the plane at the center of that texel, and not at the point: on a flat surface
// there is no error, whatever the offset, so the bias only has to cover what is not flat. A comparison sampler could not
// do it, since it takes one depth for the four texels.
// Source: Isidoro, "Shadow Mapping: GPU-based Tips and Techniques", GDC 2006.
float SampleShadow(Texture2DArray<float> maps, SamplerState pointClamp, float slice, float resolution, ShadowPlane plane,
                   float2 offset)
{
    const float2 position = plane.texel + offset - 0.5;
    const float2 first = floor(position); // The texel of the top left.
    const float2 weight = position - first;
    // At the corner that the four of them share.
    const float4 stored = maps.Gather(pointClamp, float3((first + 1.0) / resolution, slice));

    // In the order of Gather: (0, 1), (1, 1), (1, 0) and (0, 0).
    const float4 x = offset.x + float4(-weight.x, 1.0 - weight.x, 1.0 - weight.x, -weight.x);
    const float4 y = offset.y + float4(1.0 - weight.y, 1.0 - weight.y, -weight.y, -weight.y);
    const float4 isLit = step(stored, plane.depth + x * plane.slope.x + y * plane.slope.y);
    const float2 rows = lerp(isLit.wx, isLit.zy, weight.x);
    return lerp(rows.x, rows.y, weight.y);
}

#endif // REALITY_SHADOWS_SHADOW_FILTER_HLSLI
