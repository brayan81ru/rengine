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

// Of two maps that are mixed, each one takes its share of the samples of the filter, and never less than this part of them: the
// result has as many steps as with one map. It changes with the weight, so it is continuous.
static const float SHADOW_LEAST_SHARE = 0.5;

static const CasterRange ALL_CASTERS = {1.0e30, 2.0e30, false};
static const float SHADOW_ANY_HEIGHT = 1.0e30; // Of a CasterBounds that is not known.
static const uint SHADOW_CEILING_SIDE = 3; // Tiles for each axis that the last read of GetCasterBounds has. At most 5.

// What the casters around a point may do, without reading them. Heights over the plane of the surface, in meters. It is
// conservative: a caster may be lower than highest, or higher than lowest, but never the opposite.
struct CasterBounds
{
    float highest; // Of those that may hide the light. 0 or less: there are none, and the point sees all of the light.
    // Of all the texels that the filter would read. Over 0: they are casters, all of them.
    float lowest;
    float radius; // Texels around the point that lowest is of. Beyond it, nothing hides any light.
};

// Of a map whose tiles have not been read.
CasterBounds MakeUnknownBounds()
{
    CasterBounds bounds;
    bounds.highest = SHADOW_ANY_HEIGHT;
    bounds.lowest = -SHADOW_ANY_HEIGHT;
    bounds.radius = SHADOW_ANY_HEIGHT;
    return bounds;
}

// From the tiles of a level of renderer::ShadowCeilingPass that touch the square of the radius, and as many of them as side
// for each axis. Each one has a plane, and between which distances over it are its texels. A flat surface is on its own plane
// at any angle to the light: nothing is over it, and it is known without reading the map.
//
// A caster of height h only hides the light up to h * texelsPerMeter texels from the point, so a tile counts only if what it
// has is as high as it is far: reach is that, with the ellipse of the plane.
CasterBounds ReadCasterBounds(Texture2DArray<float4> ceilings, ShadowPlane plane, float radius, uint level, uint side,
                              float reach, float margin)
{
    const float tile = float(SHADOW_CEILING_TILE << level);
    const float2 first = floor((plane.texel - radius) / tile);
    const float2 last = plane.resolution / tile - 1.0;
    CasterBounds bounds;
    bounds.highest = -1.0e30;
    bounds.lowest = 1.0e30;
    bounds.radius = radius;
    for (uint i = 0; i < side * side; ++i)
    {
        const float2 index = first + float2(i % side, i / side);
        const float2 start = index * tile;
        const float2 from = max(plane.texel - radius, start);
        const float2 to = min(plane.texel + radius, start + tile);
        if (any(from >= to))
        {
            continue; // What the filter reads is not in this tile.
        }
        const float4 ceiling = ceilings.Load(int4(int2(clamp(index, 0.0, last)), int(plane.slice), int(level)));
        // The difference of the two planes is linear: its extremes are in the corners of the part that counts.
        const float2 middle = 0.5 * (from + to);
        const float over = dot(ceiling.xy, middle - start - 0.5 * tile) - plane.depth - dot(plane.slope, middle - plane.texel);
        const float spread = dot(abs(ceiling.xy - plane.slope), 0.5 * (to - from));
        const float highest = (ceiling.z + over + spread) * plane.metersPerDepth;
        const float lowest = (ceiling.w + over - spread) * plane.metersPerDepth;
        const float distance = length(max(max(from - plane.texel, plane.texel - to), 0.0));
        if (distance <= radius) // The filters are discs.
        {
            bounds.lowest = min(bounds.lowest, lowest);
        }
        if (max(highest, 0.0) * reach + margin >= distance)
        {
            bounds.highest = max(bounds.highest, highest);
        }
    }
    return bounds;
}

// Whether there is a caster in all the texels that any filter would read, each one hiding all that a texel hides.
bool IsAllHidden(ShadowPlane plane, CasterBounds bounds)
{
    return bounds.lowest * plane.hiddenPerMeter >= 1.0;
}

// The highest caster tells how far the ones that matter may be, so each level is read for what the one before has left. With
// only the depth that is nearest to the light, as in the hierarchical shadow maps of Guennebaud, Barthe and Paulin,
// "Real-time Soft Shadow Mapping by Backprojection", EGSR 2006, a surface that the light grazes would seem to shade itself.
//
// maxRadius: the widest penumbra of the map. With the margin, no more than half of a tile of the last level.
CasterBounds GetCasterBounds(ShadowConstants shadows, Texture2DArray<float4> ceilings, ShadowPlane plane, float maxRadius,
                             float texelsPerMeter)
{
    // The narrowest filter, with its bilinear footprint and some rounding.
    const float margin = shadows.minRadius + 1.5;
    const float reach = texelsPerMeter * plane.aspect;
    float radius = maxRadius + margin;
    uint level = SHADOW_CEILING_LEVELS - 1;
    CasterBounds bounds = ReadCasterBounds(ceilings, plane, radius, level, 2, reach, margin);
    while (bounds.highest > 0.0)
    {
        radius = min(bounds.highest * reach + margin, radius);
        // The least level whose tiles cover the square of the radius with SHADOW_CEILING_SIDE of them for each axis.
        const uint next = uint(
            max(ceil(log2(2.0 * radius / float(SHADOW_CEILING_TILE * (SHADOW_CEILING_SIDE - 1)))), 0.0));
        if (next >= level || IsAllHidden(plane, bounds))
        {
            break;
        }
        level = next;
        const float highest = bounds.highest;
        bounds = ReadCasterBounds(ceilings, plane, radius, level, SHADOW_CEILING_SIDE, reach, margin);
        bounds.highest = min(bounds.highest, highest);
    }
    return bounds;
}

// The four texels of a Gather, from the corner that they share.
static const float4 SHADOW_GATHER_X = float4(-0.5, 0.5, 0.5, -0.5); // (0, 1), (1, 1), (1, 0) and (0, 0).
static const float4 SHADOW_GATHER_Y = float4(0.5, 0.5, -0.5, -0.5);

// What does not change from one sample to the next one: a pixel reads up to hundreds of texels, and what is computed for each
// one of them is most of the cost. Everything is in units of the depth of the map.
struct ShadowReader
{
    float4 pattern; // Of the plane, from the corner to each texel.
    float inverseResolution;
    float slice;
    bool isComposed;
    float hiddenPerDepth;

    // The weight of the range is offset + scale * smoothstep(depth * rangeScale + rangeOffset).
    bool hasRange; // Otherwise, all the casters count.
    float rangeScale;
    float rangeOffset;
    float weightOffset;
    float weightScale;
};

// bounds: of the casters around the point, meters. Where all of them are at one side of the range, the weight is 1.
ShadowReader MakeShadowReader(ShadowMapPair maps, ShadowPlane plane, CasterRange range, CasterBounds bounds)
{
    ShadowReader reader;
    reader.pattern = SHADOW_GATHER_X * plane.slope.x + SHADOW_GATHER_Y * plane.slope.y;
    reader.inverseResolution = 1.0 / plane.resolution;
    reader.isComposed = plane.slice >= maps.firstComposed;
    reader.slice = reader.isComposed ? plane.slice - maps.firstComposed : plane.slice;
    reader.hiddenPerDepth = plane.hiddenPerMeter * plane.metersPerDepth;
    reader.hasRange = range.isFar ? bounds.lowest < range.end : bounds.highest > range.start;
    const float scale = 1.0 / (range.end - range.start);
    reader.rangeScale = scale * plane.metersPerDepth;
    reader.rangeOffset = -scale * range.start;
    reader.weightOffset = range.isFar ? 0.0 : 1.0;
    reader.weightScale = range.isFar ? 1.0 : -1.0;
    return reader;
}

// How much of the light each one of four texels hides, with the weight of the range. depth: over the plane.
//
// 1 where a texel hides it. Not a step: where something touches the surface there are texels almost at the height of the
// plane, which the rounding of the camera and of the depth would turn on and off.
float4 GetHidden(ShadowReader reader, float4 depth)
{
    float4 hidden = saturate(depth * reader.hiddenPerDepth);
    [branch]
    if (reader.hasRange)
    {
        const float4 place = saturate(depth * reader.rangeScale + reader.rangeOffset);
        hidden *= reader.weightOffset + reader.weightScale * (place * place * (3.0 - 2.0 * place));
    }
    return hidden;
}

// What four texels have over the plane, in the order of Gather. corner: the one that they share, in texels of the map.
//
// Each texel is compared with the depth of the plane at the center of that texel, and not at the point: on a flat surface
// there is no error, whatever the offset, so the bias only has to cover what is not flat. A comparison sampler could not
// do it, since it takes one depth for the four texels.
// Source: Isidoro, "Shadow Mapping: GPU-based Tips and Techniques", GDC 2006.
float4 GatherShadow(ShadowMapPair maps, SamplerState pointClamp, ShadowPlane plane, ShadowReader reader, float2 corner)
{
    const float3 place = float3(corner * reader.inverseResolution, reader.slice);
    float4 stored;
    if (reader.isComposed)
    {
        stored = maps.composedMaps.Gather(pointClamp, place);
    }
    else
    {
        stored = maps.fixedMaps.Gather(pointClamp, place);
    }
    return stored - (plane.depth + dot(corner - plane.texel, plane.slope) + reader.pattern);
}

// The corner that is nearest to a point. weight: of the texels of its right and of its bottom, for GetBilinear.
float2 GetBilinearCorner(float2 position, out float2 weight)
{
    const float2 first = floor(position - 0.5); // The texel of the top left.
    weight = position - 0.5 - first;
    return first + 1.0;
}

float GetBilinear(float4 values, float2 weight)
{
    const float2 columns = lerp(values.wz, values.xy, weight.y); // Left and right.
    return lerp(columns.x, columns.y, weight.x);
}

// The fraction of a disc around the point that is hidden by the casters of the reader. radius: texels, the shortest one of the
// ellipse of the plane. sampleCount: it may have a fraction, which is the weight of the last sample, so that the result is
// continuous when it changes.
//
// The first N points of the spiral are the whole of a disc of radius sqrt(N), for any N. They are centered, so that the
// shadow does not move. Source of the spiral: Vogel, "A Better Way to Construct the Sunflower Head", 1979.
float GetOcclusion(ShadowConstants shadows, ShadowMapPair maps, SamplerState pointClamp, ShadowPlane plane,
                   ShadowReader reader, float radius, float sampleCount)
{
    const uint whole = uint(sampleCount);
    const uint last = min(whole, SHADOW_MAX_FILTER_SAMPLES - 1);
    const float2 sum = shadows.filterSamples[whole - 1].zw + shadows.filterSamples[last].xy * frac(sampleCount);
    const float2 mean = sum / sampleCount;
    const float scale = radius / sqrt(sampleCount);
    // From the samples to the ellipse.
    const float2 stretch = plane.axis * (scale * (plane.aspect - 1.0));
    const float2 columnX = float2(scale, 0.0) + stretch * plane.axis.x;
    const float2 columnY = float2(0.0, scale) + stretch * plane.axis.y;
    const float2 center = plane.texel - columnX * mean.x - columnY * mean.y;

    float occlusion = 0.0;
    for (uint i = 0; float(i) < sampleCount; ++i)
    {
        const float2 offset = shadows.filterSamples[i].xy;
        float2 weight;
        const float2 corner = GetBilinearCorner(center + columnX * offset.x + columnY * offset.y, weight);
        const float4 hidden = GetHidden(reader, GatherShadow(maps, pointClamp, plane, reader, corner));
        occlusion += saturate(sampleCount - float(i)) * GetBilinear(hidden, weight);
    }
    // The rounding of the sum must not leave light where all is hidden.
    return saturate(occlusion / sampleCount * 1.00001);
}

// What four texels say of the height of the casters. x: the sum of the weights. y: of the depths over the plane with them. z:
// of the texels with a caster, wherever it is. hidden: with the bilinear weights.
//
// A caster hides some of the light only if it is inside of the cone that goes from the point to the disc of the light. The
// others must not change the penumbra while there is one inside; but if there is none they are the best guess, since the
// texels that are read may have missed the part of that caster that is inside. So their weight falls with the fourth
// power of how far they are.
// Source of the test of each texel against the light: Guennebaud, Barthe and Paulin, "Real-time Soft Shadow Mapping by
// Backprojection", EGSR 2006.
float3 GetDepthSum(float4 depth, float4 hidden, float4 squaredDistance, float texelsPerDepth)
{
    const float4 cone = max(depth, 0.0) * texelsPerDepth + 1.0;
    const float4 ratio = min(cone * cone / max(squaredDistance, 1.0e-4), 1.0);
    const float4 weight = hidden * ratio * ratio;
    return float3(dot(weight, 1.0), dot(weight, depth), dot(hidden, 1.0));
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
                         ShadowReader reader, float texelsPerMeter, bool isNarrow)
{
    const float texelsPerDepth = texelsPerMeter * plane.metersPerDepth;
    // To measure with the ellipse as a circle again.
    const float2 shrink = plane.axis * (1.0 / plane.aspect - 1.0);
    const float2 columnX = float2(1.0, 0.0) + shrink * plane.axis.x;
    const float2 columnY = float2(0.0, 1.0) + shrink * plane.axis.y;
    const float4 circleX = SHADOW_GATHER_X * columnX.x + SHADOW_GATHER_Y * columnY.x;
    const float4 circleY = SHADOW_GATHER_X * columnX.y + SHADOW_GATHER_Y * columnY.y;

    float3 sum = 0.0;
    // First, all the 4x4 texels that a disc of up to 1.5 texels reads: nothing that touches the surface may be missed, however
    // thin. Their weights are 0 at the border, so they are continuous when the point changes of texel. And then the rest, less
    // and less dense.
    const float2 center = floor(plane.texel - 0.5) + 1.0;
    const uint count = isNarrow ? SHADOW_RING_SAMPLES
        : plane.isLocal                 ? shadows.localSearchSampleCount
                                        : shadows.searchSampleCount;
    for (uint i = 0; i < count + 4; ++i)
    {
        float2 corner;
        float4 weights;
        if (i < 4)
        {
            corner = center + float2(i & 1u, i >> 1u) * 2.0 - 1.0;
            const float2 offset = corner - plane.texel;
            weights = saturate(1.0 - 0.5 * abs(offset.x + SHADOW_GATHER_X))
                * saturate(1.0 - 0.5 * abs(offset.y + SHADOW_GATHER_Y));
        }
        else
        {
            const uint index = i - 4;
            const float scale = index < SHADOW_RING_SAMPLES ? 1.0 : plane.searchScale;
            const float2 offset = plane.isLocal ? shadows.localSearchSamples[index].xy : shadows.searchSamples[index].xy;
            float2 weight;
            corner = GetBilinearCorner(plane.texel + offset * scale, weight);
            weights = float4(1.0 - weight.x, weight.x, weight.x, 1.0 - weight.x)
                * float4(weight.y, weight.y, 1.0 - weight.y, 1.0 - weight.y);
        }
        const float4 depth = GatherShadow(maps, pointClamp, plane, reader, corner);
        const float2 offset = corner - plane.texel;
        const float2 circle = columnX * offset.x + columnY * offset.y;
        const float4 x = circle.x + circleX;
        const float4 y = circle.y + circleY;
        sum += GetDepthSum(depth, GetHidden(reader, depth) * weights, x * x + y * y, texelsPerDepth);
    }
    CasterSearch search;
    search.height = sum.x > 0.0 ? sum.y / sum.x * plane.metersPerDepth : 0.0;
    search.confidence = saturate(4.0 * sum.z); // A quarter of a texel is enough.
    return search;
}

#endif // REALITY_SHADOWS_SHADOW_FILTER_HLSLI
