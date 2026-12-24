// How much of the source of a point or spot light a point sees, from the maps of renderer::LocalShadows. It depends on the
// point and on the light, never on the camera, and there is no noise: see docs/architecture/shadows.md.
//
// The penumbra is that of a sphere, by similar triangles, as in Fernando, "Percentage-Closer Soft Shadows", SIGGRAPH 2005
// Sketches: with the light at the origin, the point at z and what hides it at b, both along the axis of the map, the disc of the
// light is seen through b with a radius of sourceRadius * (1 / b - 1 / z) tangents. A map stores depthScale / z + depthOffset, so
// the heights over the plane, in 1 / meters, are the difference of depths, and ShadowFilter.hlsli works as with the Sun.
#ifndef REALITY_SHADOWS_LOCAL_SHADOWS_HLSLI
#define REALITY_SHADOWS_LOCAL_SHADOWS_HLSLI

#include "Shadows/ShadowConstants.hlsli"
#include "Shadows/ShadowFilter.hlsli"

// ShaderTypes/LocalShadowData.h and LocalShadowFaceData.h, where each field is explained: the build fails if their layouts
// differ.
struct LocalShadowData
{
    float3 position;
    float depthScale;
    float3 right;
    float depthOffset;
    float3 up;
    float sourceRadius;
    float3 forward;
    float strength;
    uint faceCount;
    uint firstFace;
    uint firstPreviousFace;
    float previousBlend;
    float readiness;
    float reserved0;
    float reserved1;
    float reserved2;
};

struct LocalShadowFaceData
{
    float2 center;
    float focal;
    uint slice;
    float maxRadius;
    float receiverError;
    uint wideFace;
    uint debugState;
};

static const uint LOCAL_SHADOW_NO_FACE = 0xFFFFFFFF; // LocalShadowFaceData::kNoFace.

// A vector in the axes of a face, from the ones of the light: x along right, y along up and z along forward. The faces are
// those of renderer::LocalShadowShape.
float3 ToFaceSpace(uint face, float3 v)
{
    switch (face)
    {
    case 1:
        return float3(-v.z, v.y, v.x);
    case 2:
        return float3(v.z, v.y, -v.x);
    case 3:
        return float3(v.x, -v.z, v.y);
    case 4:
        return float3(v.x, v.z, -v.y);
    case 5:
        return float3(-v.x, v.y, -v.z);
    default:
        return v;
    }
}

// Which face of the light sees a point, and how much of its shadow comes from it. axis: one of the three pairs of opposite
// faces. Near an edge of the cube both faces see the point, and a corner is seen by three: they are mixed, with weights that
// are equal in the edge, so the shadow is continuous although their texels are not the same.
struct LocalShadowFaceChoice
{
    uint face;
    float weight; // Not normalized. 1 for the face where the point is.
};

LocalShadowFaceChoice ChooseLocalShadowFace(ShadowConstants shadows, LocalShadowData light, float focal, float3 position,
                                            uint axis)
{
    LocalShadowFaceChoice choice;
    choice.face = 0;
    choice.weight = axis == 0 ? 1.0 : 0.0;
    if (light.faceCount == 1)
    {
        return choice;
    }
    const float3 place = float3(position.z, position.x, position.y);
    choice.face = axis == 0 ? (place.x >= 0.0 ? 0 : 5) : 2 * axis - (place[axis] >= 0.0 ? 1 : 0);
    const float largest = max(abs(place.x), max(abs(place.y), abs(place.z)));
    // Texels, in this face, from the edge to the point, if the point is out of it.
    const float outside = (largest / max(abs(place[axis]), 1.0e-6) - 1.0) * focal;
    choice.weight = choice.face < light.faceCount ? saturate(1.0 - outside / max(shadows.localFaceBlend, 1.0e-3)) : 0.0;
    return choice;
}

// The surface in the tile of a face. position, from the light, and normal: in the axes of the face, with position.z > 0.
// cosine: between the normal and the light, greater than 0.
//
// With d the position and N the normal, the depth of the plane at the tangents (u, v) is linear in them:
// 1 / z = (N.x * u + N.y * v + N.z) / dot(N, d). So the comparison with the plane is exact here too.
ShadowPlane MakePunctualPlane(ShadowConstants shadows, LocalShadowData light, LocalShadowFaceData face, float atlasSize,
                              float3 position, float3 normal, float cosine)
{
    const float limited = max(cosine, 1.0 / sqrt(1.0 + shadows.maxSlope * shadows.maxSlope));
    const float sine = sqrt(saturate(1.0 - cosine * cosine));
    const float tangent = min(sine / limited, shadows.maxSlope);

    // As with the Sun, see MakeShadowPlane. A texel measures more the farther it is from the light.
    const float texelSize = position.z / face.focal;
    float3 biased = position + normal * (shadows.normalBias * texelSize * sine);
    const float distance = length(biased);
    const float towardsLight = (shadows.depthBias + shadows.slopeBias * tangent) * texelSize
        + face.receiverError * sqrt(1.0 + tangent * tangent);
    biased *= 1.0 - min(towardsLight / distance, 0.5); // Along the ray: it stays in the same texel.

    const float inverseZ = 1.0 / biased.z;
    const float2 offset = float2(biased.x, -biased.y) * inverseZ; // Tangents. +Y goes to the first row.
    ShadowPlane plane;
    plane.texel = face.center + offset * face.focal;
    plane.depth = light.depthScale * inverseZ + light.depthOffset;
    plane.slope = float2(normal.x, -normal.y) * (-light.depthScale / (limited * length(biased) * face.focal));
    plane.metersPerDepth = 1.0 / light.depthScale;
    plane.hiddenPerMeter = 4.0 * face.focal * position.z; // In a quarter of a texel.
    plane.slice = face.slice;
    plane.resolution = atlasSize;
    plane.axis = float2(1.0, 0.0);
    plane.aspect = 1.0;
    plane.isLocal = true;
    plane.searchScale = face.maxRadius / max(shadows.maxRadius, 1.0e-3);
    if (shadows.filter == SHADOW_FILTER_PCSS)
    {
        // The disc of the light is perpendicular to the ray, and not to the axis: the plane of the map cuts its cone along an
        // ellipse, length(d) / z times longer away from the center.
        const float squared = dot(offset, offset);
        plane.axis = squared > 1.0e-8 ? offset / sqrt(squared) : plane.axis;
        plane.aspect = sqrt(1.0 + squared);
    }
    return plane;
}

// The fraction of the light that the casters of the reader hide, all of them at one height, from one tile. radius: the longest
// one of the penumbra, texels.
float GetPunctualOcclusion(ShadowConstants shadows, ShadowMapPair maps, SamplerState pointClamp, ShadowPlane plane,
                           ShadowReader reader, float height, float texelsPerMeter, float maxRadius, out float radius)
{
    // Neither narrower than minRadius along each axis nor longer than what the tile has around.
    const float narrow = min(height * texelsPerMeter, maxRadius / plane.aspect);
    radius = max(narrow * plane.aspect, shadows.minRadius);
    const float shortest = max(narrow, shadows.minRadius);
    plane.aspect = radius / shortest;
    const float sampleCount = clamp(radius * shadows.samplesPerTexel, 8.0, float(shadows.localFilterSampleCount));
    return GetOcclusion(shadows, maps, pointClamp, plane, reader, shortest, sampleCount);
}

struct LocalShadowSample
{
    float visibility;
    float penumbra; // As ShadowSample::penumbra, the longest radius, over the largest one of the tile.
};

// In one face, with its two tiles: what is so near to the light that its penumbra does not fit in the first one is read in the
// wide one, as the far layer of the Sun.
LocalShadowSample GetFaceShadow(ShadowConstants shadows, Texture2DArray<float> atlas, Texture2DArray<float4> ceilings,
                                StructuredBuffer<LocalShadowFaceData> faces, SamplerState pointClamp, float atlasSize,
                                LocalShadowData light, LocalShadowFaceData face, float3 position, float3 normal,
                                float cosine)
{
    ShadowMapPair maps;
    maps.fixedMaps = atlas;
    maps.composedMaps = atlas;
    maps.firstComposed = 1.0e9;
    LocalShadowSample result;
    result.visibility = 1.0;
    result.penumbra = 0.0;
    ShadowPlane plane = MakePunctualPlane(shadows, light, face, atlasSize, position, normal, cosine);
    if (shadows.filter != SHADOW_FILTER_PCSS)
    {
        result.visibility -= GetOcclusion(shadows, maps, pointClamp, plane,
                                          MakeShadowReader(maps, plane, ALL_CASTERS, MakeUnknownBounds()),
                                          shadows.maxRadius,
                                          float(shadows.localFilterSampleCount));
        return result;
    }

    const bool isWideUsed = face.wideFace != LOCAL_SHADOW_NO_FACE && shadows.isUsingFarLayer != 0 && light.sourceRadius > 0.0;
    CasterRange range = ALL_CASTERS;
    if (isWideUsed)
    {
        range.end = face.maxRadius / (light.sourceRadius * face.focal * plane.aspect);
        range.start = 0.5 * range.end;
    }
    // Once for each layer: a loop, so that the code is there only once.
    for (uint layer = 0; layer < (isWideUsed ? 2 : 1); ++layer)
    {
        LocalShadowFaceData tile = face;
        if (layer == 1)
        {
            range.isFar = true;
            tile = faces[face.wideFace];
            plane = MakePunctualPlane(shadows, light, tile, atlasSize, position, normal, cosine);
        }
        const float texelsPerMeter = light.sourceRadius * tile.focal;
        // As with the Sun, most points need no more than the bounds.
        const CasterBounds bounds = GetCasterBounds(shadows, ceilings, plane, tile.maxRadius, texelsPerMeter);
        if (bounds.highest <= (layer == 1 ? range.start : 0.0) || (layer == 0 && bounds.lowest >= range.end))
        {
            continue;
        }
        if (IsAllHidden(plane, bounds) && (layer == 1 ? bounds.lowest >= range.end : bounds.highest <= range.start))
        {
            result.visibility = 0.0;
            result.penumbra = saturate(bounds.highest * texelsPerMeter * plane.aspect / tile.maxRadius);
            return result;
        }
        const bool isNarrow = layer == 0 && bounds.highest * texelsPerMeter * plane.aspect <= SHADOW_NARROW_RADIUS;
        const ShadowReader reader = MakeShadowReader(maps, plane, range, bounds);
        const CasterSearch search = FindCasters(shadows, maps, pointClamp, plane, reader, texelsPerMeter, isNarrow);
        if (search.confidence > 0.0)
        {
            float radius;
            const float occlusion = search.confidence
                * GetPunctualOcclusion(shadows, maps, pointClamp, plane, reader, search.height, texelsPerMeter,
                                       tile.maxRadius, radius);
            result.penumbra = layer == 0 || occlusion > 1.0 - result.visibility ? radius / tile.maxRadius : result.penumbra;
            result.visibility = saturate(result.visibility - occlusion);
        }
    }
    return result;
}

// 0: the light is hidden, or its map is not ready yet. 1: all of it is seen. index: PunctualLightData::shadow, not
// PUNCTUAL_LIGHT_NO_SHADOW. position: relative to the camera. normal and shadingNormal: as in GetSunShadow.
LocalShadowSample GetPunctualShadow(ShadowConstants shadows, Texture2DArray<float> atlas, Texture2DArray<float4> ceilings,
                                    StructuredBuffer<LocalShadowData> lights, StructuredBuffer<LocalShadowFaceData> faces,
                                    SamplerState pointClamp, uint index, float3 position, float3 normal,
                                    float3 shadingNormal)
{
    const LocalShadowData light = lights[index];
    LocalShadowSample result;
    result.visibility = 0.0;
    result.penumbra = 0.0;
    float occlusion = 1.0;
    if (light.faceCount == 0)
    {
        result.visibility = 1.0 - light.strength;
        return result;
    }
    const float3 fromLight = position - light.position;
    const float distance = length(fromLight);
    float cosine = -dot(normal, fromLight) / distance;
    if (cosine < shadows.grazingCosine)
    {
        const float smooth = -dot(shadingNormal, fromLight) / distance;
        normal = smooth > cosine ? shadingNormal : normal;
        cosine = max(smooth, cosine);
    }
    // Behind the surface there is no light, and a map could not tell.
    if (cosine > 0.0)
    {
        float width;
        float height;
        float sliceCount;
        atlas.GetDimensions(width, height, sliceCount);
        const float3 place =
            float3(dot(fromLight, light.right), dot(fromLight, light.up), dot(fromLight, light.forward));
        const float3 placeNormal = float3(dot(normal, light.right), dot(normal, light.up), dot(normal, light.forward));
        for (uint map = 0; map < (light.previousBlend > 0.0 ? 2 : 1); ++map)
        {
            const uint firstFace = map == 0 ? light.firstFace : light.firstPreviousFace;
            const float focal = faces[firstFace].focal; // The same in all of them.
            float sum = 0.0;
            float weights = 0.0;
            for (uint axis = 0; axis < (light.faceCount == 1 ? 1 : 3); ++axis)
            {
                const LocalShadowFaceChoice choice = ChooseLocalShadowFace(shadows, light, focal, place, axis);
                const float3 facePosition = ToFaceSpace(choice.face, place);
                if (choice.weight <= 0.0 || facePosition.z <= 0.0)
                {
                    continue;
                }
                const LocalShadowSample face =
                    GetFaceShadow(shadows, atlas, ceilings, faces, pointClamp, width, light, faces[firstFace + choice.face],
                                  facePosition, ToFaceSpace(choice.face, placeNormal), min(cosine, 1.0));
                sum += choice.weight * (1.0 - face.visibility);
                weights += choice.weight;
                result.penumbra = max(result.penumbra, face.penumbra);
            }
            // What is all light or all shadow stays exactly so: the division of a GPU may round 1 down.
            const float mapOcclusion = weights > 0.0 ? saturate(sum / weights * 1.00001) : 0.0;
            occlusion = map == 0 ? mapOcclusion : lerp(occlusion, mapOcclusion, light.previousBlend);
        }
        result.visibility = saturate(1.0 - occlusion) * saturate(cosine / shadows.grazingCosine);
    }
    result.visibility = lerp(1.0, result.visibility * light.readiness, light.strength);
    return result;
}

float GetPunctualVisibility(ShadowConstants shadows, Texture2DArray<float> atlas, Texture2DArray<float4> ceilings,
                            StructuredBuffer<LocalShadowData> lights, StructuredBuffer<LocalShadowFaceData> faces,
                            SamplerState pointClamp, uint index, float3 position, float3 normal, float3 shadingNormal)
{
    return GetPunctualShadow(shadows, atlas, ceilings, lights, faces, pointClamp, index, position, normal, shadingNormal)
        .visibility;
}

#endif // REALITY_SHADOWS_LOCAL_SHADOWS_HLSLI
