// Reads one shadow map. It knows nothing of cascades: the shadows of every light can use it. Depth is reversed: the
// greatest is the nearest to the light. The samples are always the same ones, so the result depends only on the point.
#ifndef REALITY_SHADOWS_SHADOW_FILTER_HLSLI
#define REALITY_SHADOWS_SHADOW_FILTER_HLSLI

#include "Shadows/ShadowConstants.hlsli"

// Two arrays of maps that are read as one: slices from firstComposed on are of the second one. See renderer::ShadowMaps.
struct ShadowMapPair
{
    Texture2DArray<float> fixedMaps;
    Texture2DArray<float> composedMaps;
    float firstComposed;
};

// The surface that receives the shadow, as its map sees it: a plane that goes through a point.
struct ShadowPlane
{
    float2 texel; // The center of the texel (i, j) is at (i + 0.5, j + 0.5).
    float depth; // Of the map, there.
    float2 slope; // How much that depth changes for each texel.
    float metersPerDepth;
    float hiddenPerMeter; // How fast what is over the plane hides the light, see GetHidden.
    float slice;
    float resolution; // Texels of the side of the map.

    // The disc of the light, seen in the plane of the map: a circle for the Sun, and an ellipse off the axis of a perspective
    // map, aspect times longer along axis, which is normalized. See LocalShadows.hlsli.
    float2 axis;
    float aspect;
    bool isLocal; // Of a point or spot light: they have their own samples for the search.
    float searchScale; // Of the wide samples of the search: the widest penumbra of the map over the one of the constants.
};

// The casters that count, by their height over the plane, in meters along the light: those that are under start, or those
// that are over end, with a smooth step between both. The weights of the two groups add up to 1.
struct CasterRange
{
    float start;
    float end;
    bool isFar;
};

// The first samples of the search, which are enough for penumbras of up to that radius: ShadowSampleDisk::MakeSearch.
static const uint SHADOW_RING_SAMPLES = 8;
static const float SHADOW_NARROW_RADIUS = 4.0;

static const CasterRange ALL_CASTERS = {1.0e30, 2.0e30, false};

// 1 where a texel hides the light, from what it has over the plane. Not a step: where something touches the surface there
// are texels almost at the height of the plane, which the rounding of the camera and of the depth would turn on and off.
float4 GetHidden(ShadowPlane plane, float4 height)
{
    return saturate(height * plane.hiddenPerMeter);
}

float4 GetCasterWeight(CasterRange range, float4 height)
{
    const float4 farPart = smoothstep(range.start, range.end, height);
    return range.isFar ? farPart : 1.0 - farPart;
}

// Four texels of a map.
struct ShadowTexels
{
    float4 x; // From the point of the plane to the center of each one, texels.
    float4 y;
    float4 height; // Of what each one has over the plane, meters.
};

// corner: the one that the four of them share, in texels of the map.
//
// Each texel is compared with the depth of the plane at the center of that texel, and not at the point: on a flat surface
// there is no error, whatever the offset, so the bias only has to cover what is not flat. A comparison sampler could not
// do it, since it takes one depth for the four texels.
// Source: Isidoro, "Shadow Mapping: GPU-based Tips and Techniques", GDC 2006.
ShadowTexels GatherShadow(ShadowMapPair maps, SamplerState pointClamp, ShadowPlane plane, float2 corner)
{
    // In the order of Gather: (0, 1), (1, 1), (1, 0) and (0, 0).
    const float2 offset = corner - plane.texel;
    ShadowTexels texels;
    texels.x = offset.x + float4(-0.5, 0.5, 0.5, -0.5);
    texels.y = offset.y + float4(0.5, 0.5, -0.5, -0.5);
    float4 stored;
    if (plane.slice < maps.firstComposed)
    {
        stored = maps.fixedMaps.Gather(pointClamp, float3(corner / plane.resolution, plane.slice));
    }
    else
    {
        stored = maps.composedMaps.Gather(pointClamp, float3(corner / plane.resolution, plane.slice - maps.firstComposed));
    }
    texels.height = (stored - (plane.depth + texels.x * plane.slope.x + texels.y * plane.slope.y)) * plane.metersPerDepth;
    return texels;
}

// The corner that is nearest to a point, and the bilinear weight there of its four texels.
float2 GetBilinear(float2 position, out float4 weights)
{
    const float2 first = floor(position - 0.5); // The texel of the top left.
    const float2 weight = position - 0.5 - first;
    weights = float4(1.0 - weight.x, weight.x, weight.x, 1.0 - weight.x)
        * float4(weight.y, weight.y, 1.0 - weight.y, 1.0 - weight.y);
    return first + 1.0;
}

// The fraction of a disc around the point that is hidden by the casters of the range. radius: texels, the shortest one of the
// ellipse of the plane. sampleCount: it may
// have a fraction, which is the weight of the last sample, so that the result is continuous when it changes.
//
// The first N points of the spiral are the whole of a disc of radius sqrt(N), for any N. They are centered, so that the
// shadow does not move. Source of the spiral: Vogel, "A Better Way to Construct the Sunflower Head", 1979.
float GetOcclusion(ShadowConstants shadows, ShadowMapPair maps, SamplerState pointClamp, ShadowPlane plane,
                   CasterRange range, float radius, float sampleCount)
{
    const uint whole = uint(sampleCount);
    const uint last = min(whole, SHADOW_MAX_FILTER_SAMPLES - 1);
    const float2 sum = shadows.filterSamples[whole - 1].zw + shadows.filterSamples[last].xy * frac(sampleCount);
    const float2 mean = sum / sampleCount;
    const float scale = radius / sqrt(sampleCount);

    float occlusion = 0.0;
    for (uint i = 0; float(i) < sampleCount; ++i)
    {
        float4 weights;
        float2 offset = (shadows.filterSamples[i].xy - mean) * scale;
        offset += plane.axis * (dot(offset, plane.axis) * (plane.aspect - 1.0));
        const float2 corner = GetBilinear(plane.texel + offset, weights);
        const ShadowTexels texels = GatherShadow(maps, pointClamp, plane, corner);
        occlusion += saturate(sampleCount - float(i))
            * dot(GetHidden(plane, texels.height) * weights, GetCasterWeight(range, texels.height));
    }
    // The rounding of the sum must not leave light where all is hidden.
    return saturate(occlusion / sampleCount * 1.00001);
}

// What the texels say of the height of the casters. x: the sum of the weights. y: of the heights with them. z: of the
// texels with a caster, wherever it is.
//
// A caster hides some of the light only if it is inside of the cone that goes from the point to the disc of the light. The
// others must not change the penumbra while there is one inside; but if there is none they are the best guess, since the
// texels that are read may have missed the part of that caster that is inside. So their weight falls with the fourth
// power of how far they are.
// Source of the test of each texel against the light: Guennebaud, Barthe and Paulin, "Real-time Soft Shadow Mapping by
// Backprojection", EGSR 2006.
float3 GetHeightSum(ShadowPlane plane, ShadowTexels texels, CasterRange range, float4 weights, float texelsPerMeter)
{
    const float4 cone = max(texels.height, 0.0) * texelsPerMeter + 1.0;
    // With the ellipse as a circle again.
    const float4 along = texels.x * plane.axis.x + texels.y * plane.axis.y;
    const float4 squared =
        texels.x * texels.x + texels.y * texels.y + along * along * (1.0 / (plane.aspect * plane.aspect) - 1.0);
    const float4 ratio = min(cone * cone / max(squared, 1.0e-4), 1.0);
    const float4 found = GetHidden(plane, texels.height) * weights * GetCasterWeight(range, texels.height);
    const float4 weight = found * ratio * ratio;
    return float3(dot(weight, 1.0), dot(weight, texels.height), dot(found, 1.0));
}

// Whether some caster of more than that height over the plane, in meters, may hide the light. It may say yes when there is
// none, but never the opposite. See renderer::ShadowCeilingPass. texelsPerMeter: as in FindCasters, and not 0.
//
// A caster of height h only hides the light up to h * texelsPerMeter texels from the point, so what a tile has must be as
// high as it is far. The plane may go down on the way, but if the light is small a caster gains height faster than the
// plane loses it: the lowest one that counts in each tile is the one to compare with. With a large light that grazes the
// surface it is not so, and the answer is yes.
bool HasCastersOver(Texture2DArray<float> ceilings, SamplerState pointClamp, ShadowPlane plane, float height,
                    float texelsPerMeter)
{
    texelsPerMeter *= plane.aspect;
    const float slope = abs(plane.slope.x) + abs(plane.slope.y);
    if (slope * plane.metersPerDepth * texelsPerMeter > 0.9)
    {
        return true;
    }
    static const float MARGIN = 2.0; // Texels: the bilinear footprint, and half of the diagonal of one.
    const float2 corner = round(plane.texel / SHADOW_CEILING_TILE) * SHADOW_CEILING_TILE; // Of the four nearest tiles.
    const float4 ceiling = ceilings.Gather(pointClamp, float3(corner / plane.resolution, plane.slice));

    // From the point to each tile, in the order of Gather.
    const float2 offset = plane.texel - corner;
    const float4 x = max(offset.x * float4(1.0, -1.0, -1.0, 1.0), 0.0);
    const float4 y = max(offset.y * float4(-1.0, -1.0, 1.0, 1.0), 0.0);
    const float4 lowest = max(height, (sqrt(x * x + y * y) - MARGIN) / texelsPerMeter);
    const float4 descent = (lowest * texelsPerMeter + MARGIN) * slope;
    return any((ceiling - plane.depth + descent) * plane.metersPerDepth > lowest);
}

struct CasterSearch
{
    float height; // The mean one of the casters, meters.
    // From 0, nothing was found, to 1. The shadow is multiplied by it: something thin that only a few texels see would
    // otherwise appear from one point to the next one.
    float confidence;
};

// The search of the blockers of Fernando, "Percentage-Closer Soft Shadows", SIGGRAPH 2005 Sketches. texelsPerMeter: radius
// of the penumbra for each meter of height. isNarrow: no caster has a penumbra of more than SHADOW_NARROW_RADIUS.
CasterSearch FindCasters(ShadowConstants shadows, ShadowMapPair maps, SamplerState pointClamp, ShadowPlane plane,
                         CasterRange range, float texelsPerMeter, bool isNarrow)
{
    float3 sum = 0.0;
    // All the 4x4 texels that a disc of up to 1.5 texels reads: nothing that touches the surface may be missed, however
    // thin. Their weights are 0 at the border, so they are continuous when the point changes of texel.
    const float2 center = floor(plane.texel - 0.5) + 1.0;
    for (uint corner = 0; corner < 4; ++corner)
    {
        const float2 offset = float2(corner & 1u, corner >> 1u) * 2.0 - 1.0;
        const ShadowTexels texels = GatherShadow(maps, pointClamp, plane, center + offset);
        const float4 weights = saturate(1.0 - 0.5 * abs(texels.x)) * saturate(1.0 - 0.5 * abs(texels.y));
        sum += GetHeightSum(plane, texels, range, weights, texelsPerMeter);
    }
    // And the rest, less and less dense.
    const uint count = isNarrow ? SHADOW_RING_SAMPLES
        : plane.isLocal                 ? shadows.localSearchSampleCount
                                        : shadows.searchSampleCount;
    for (uint i = 0; i < count; ++i)
    {
        float4 weights;
        const float scale = i < SHADOW_RING_SAMPLES ? 1.0 : plane.searchScale;
        const float2 offset = plane.isLocal ? shadows.localSearchSamples[i].xy : shadows.searchSamples[i].xy;
        const float2 position = GetBilinear(plane.texel + offset * scale, weights);
        sum += GetHeightSum(plane, GatherShadow(maps, pointClamp, plane, position), range, weights, texelsPerMeter);
    }
    CasterSearch search;
    search.height = sum.x > 0.0 ? sum.y / sum.x : 0.0;
    search.confidence = saturate(4.0 * sum.z); // A quarter of a texel is enough.
    return search;
}

#endif // REALITY_SHADOWS_SHADOW_FILTER_HLSLI
