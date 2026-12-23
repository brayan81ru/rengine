// How much of the Sun a point sees, from the maps of renderer::CascadedShadows. It depends on the point and on where the
// camera is, never on where it looks, and there is no noise: see docs/architecture/shadows.md.
//
// Sources: Engel, "Cascaded Shadow Maps", ShaderX5, 2006; Valient, "Stable Rendering of Cascaded Shadow Maps", ShaderX6,
// 2008.
#ifndef REALITY_SHADOWS_CASCADED_SHADOWS_HLSLI
#define REALITY_SHADOWS_CASCADED_SHADOWS_HLSLI

#include "Shadows/ShadowConstants.hlsli"
#include "Shadows/ShadowFilter.hlsli"

// Which cascades a point uses.
struct CascadeChoice
{
    uint index; // cascadeCount or more: it is too far for shadows.
    float blend; // Of the next one, in [0, 1]. After the last one there is no shadow.
};

// Those of renderer::ShadowView.
ShadowMapPair MakeShadowMapPair(ShadowConstants shadows, Texture2DArray<float> fixedMaps,
                                Texture2DArray<float> composedMaps)
{
    ShadowMapPair maps;
    maps.fixedMaps = fixedMaps;
    maps.composedMaps = composedMaps;
    maps.firstComposed = float(shadows.cascadeCount);
    return maps;
}

// distance: to the camera.
CascadeChoice ChooseCascade(ShadowConstants shadows, float distance)
{
    CascadeChoice choice;
    choice.index = 0;
    while (choice.index < shadows.cascadeCount && distance >= shadows.cascades[choice.index].radius)
    {
        ++choice.index;
    }
    const float radius = shadows.cascades[min(choice.index, SHADOW_MAX_CASCADES - 1)].radius;
    choice.blend = smoothstep(radius * (1.0 - shadows.transition), radius, distance);
    return choice;
}

float3 ToLightSpace(ShadowConstants shadows, float3 v)
{
    return float3(dot(shadows.right, v), dot(shadows.up, v), dot(shadows.toLight, v));
}

// position: in the axes of the light.
float2 GetShadowTexel(ShadowConstants shadows, ShadowCascadeData cascade, float3 position)
{
    const float2 offset = position.xy - cascade.center.xy;
    return float2(offset.x, -offset.y) / cascade.texelSize + 0.5 * shadows.resolution;
}

// The surface in the map of a cascade. position and normal: in the axes of the light, and normal.z > 0.
ShadowPlane MakeShadowPlane(ShadowConstants shadows, ShadowCascadeData cascade, float3 position, float3 normal)
{
    const float sine = sqrt(saturate(1.0 - normal.z * normal.z));
    const float tangent = min(sine / normal.z, shadows.maxSlope);

    // The bias is a fraction of a texel, whatever its size.
    // Source of the offset along the normal: Holbert, "Saying Goodbye to Shadow Acne", GDC 2011.
    float3 biased = position + normal * (shadows.normalBias * cascade.texelSize * sine);
    biased.z += (shadows.depthBias + shadows.slopeBias * tangent) * cascade.texelSize;

    // And the plane goes up, along its normal, what the level of detail of the image may take from it. Where the cascade
    // ends, and not at this distance: a bias that changes with the camera would make texels appear and disappear.
    biased.z += shadows.receiverError * cascade.radius * sqrt(1.0 + tangent * tangent);

    ShadowPlane plane;
    plane.texel = GetShadowTexel(shadows, cascade, biased);
    plane.depth = biased.z * cascade.depthScale + cascade.depthOffset;
    // -normal.xy / normal.z in meters for each meter, with the length limited.
    const float2 gradient = sine > 0.0 ? normal.xy * (-tangent / sine) : 0.0;
    plane.slope = float2(gradient.x, -gradient.y) * (cascade.texelSize * cascade.depthScale);
    plane.metersPerDepth = 1.0 / cascade.depthScale;
    plane.hiddenPerMeter = 4.0 / cascade.texelSize; // In a quarter of a texel.
    plane.slice = cascade.slice;
    plane.resolution = shadows.resolution;
    plane.axis = float2(1.0, 0.0);
    plane.aspect = 1.0;
    plane.isLocal = false;
    plane.searchScale = 1.0;
    return plane;
}

struct ShadowSample
{
    float visibility;
    // Radius of the penumbra, in texels of the map that gave it. 0 without casters, and without PCSS. For the debug view.
    float penumbra;
};

// The fraction of the disc of the light that the casters of the range hide, all of them at one height, from one map.
// Source: Fernando, "Percentage-Closer Soft Shadows", SIGGRAPH 2005 Sketches. With parallel light and a disc, the
// penumbra of a caster is another disc, uniform, whose radius is its height by the tangent of the angular radius.
float GetPenumbraOcclusion(ShadowConstants shadows, ShadowMapPair maps, SamplerState pointClamp, uint index,
                           float3 position, float3 normal, CasterRange range, float height, out float radius)
{
    const ShadowCascadeData cascade = shadows.cascades[index];
    radius = clamp(height * shadows.tanAngularRadius / cascade.texelSize, shadows.minRadius, shadows.maxRadius);
    // A narrow penumbra has few texels, and more samples would read them again.
    const float sampleCount = clamp(radius * shadows.samplesPerTexel, 8.0, float(shadows.filterSampleCount));
    return GetOcclusion(shadows, maps, pointClamp, MakeShadowPlane(shadows, cascade, position, normal), range, radius,
                        sampleCount);
}

// PCSS in two layers: a map gives penumbras of up to maxRadius texels, so the casters whose penumbra would be wider are
// read in the next ones, which cover this point too. Each layer has its own search, so the shadow of a chair is sharp
// inside of the wide penumbra of a building.
ShadowSample GetSoftShadow(ShadowConstants shadows, ShadowMapPair maps, Texture2DArray<float> ceilings,
                           SamplerState pointClamp, uint index, float3 position, float3 normal)
{
    const uint last = shadows.cascadeCount - 1;
    const ShadowCascadeData cascade = shadows.cascades[index];
    const bool hasFarLayer = shadows.isUsingFarLayer != 0 && index < last && shadows.tanAngularRadius > 0.0;

    CasterRange range = ALL_CASTERS;
    if (hasFarLayer)
    {
        range.end = shadows.maxRadius * cascade.texelSize / shadows.tanAngularRadius;
        range.start = 0.5 * range.end;
    }
    ShadowSample result;
    result.visibility = 1.0;
    result.penumbra = 0.0;
    const ShadowPlane plane = MakeShadowPlane(shadows, cascade, position, normal);
    const float texelsPerMeter = shadows.tanAngularRadius / cascade.texelSize;
    const bool isNarrow = texelsPerMeter == 0.0
        || !HasCastersOver(ceilings, pointClamp, plane, SHADOW_NARROW_RADIUS / texelsPerMeter, texelsPerMeter);
    const CasterSearch nearest = FindCasters(shadows, maps, pointClamp, plane, range, texelsPerMeter, isNarrow);
    if (nearest.confidence > 0.0)
    {
        result.visibility -= nearest.confidence
            * GetPenumbraOcclusion(shadows, maps, pointClamp, index, position, normal, range, nearest.height,
                                   result.penumbra);
    }
    if (!hasFarLayer)
    {
        return result;
    }

    range.isFar = true;
    const uint searched = min(index + 2, last);
    const ShadowCascadeData coarse = shadows.cascades[searched];
    const ShadowPlane coarsePlane = MakeShadowPlane(shadows, coarse, position, normal);
    const float coarseTexelsPerMeter = shadows.tanAngularRadius / coarse.texelSize;
    if (!HasCastersOver(ceilings, pointClamp, coarsePlane, range.start, coarseTexelsPerMeter))
    {
        return result;
    }
    const CasterSearch farthest = FindCasters(shadows, maps, pointClamp, coarsePlane, range, coarseTexelsPerMeter,
                                              false);
    if (farthest.confidence > 0.0)
    {
        // The finest map where the penumbra fits, with a smooth step to the next one.
        const float fineRadius = farthest.height * shadows.tanAngularRadius / shadows.cascades[index + 1].texelSize;
        const float blend =
            index + 1 < searched ? smoothstep(0.65 * shadows.maxRadius, shadows.maxRadius, fineRadius) : 0.0;
        float occlusion = 0.0;
        float radius = 0.0;
        if (blend < 1.0)
        {
            occlusion = (1.0 - blend) * GetPenumbraOcclusion(shadows, maps, pointClamp, index + 1, position, normal, range,
                                                             farthest.height, radius);
        }
        if (blend > 0.0)
        {
            occlusion += blend * GetPenumbraOcclusion(shadows, maps, pointClamp, searched, position, normal, range,
                                                      farthest.height, radius);
        }
        occlusion *= farthest.confidence;
        result.penumbra = occlusion > 1.0 - result.visibility ? radius : result.penumbra;
        result.visibility = saturate(result.visibility - occlusion);
    }
    return result;
}

// In one cascade. position and normal: in the axes of the light, and normal.z > 0.
ShadowSample GetCascadeShadow(ShadowConstants shadows, ShadowMapPair maps, Texture2DArray<float> ceilings,
                              SamplerState pointClamp, uint index, float3 position, float3 normal)
{
    if (shadows.filter == SHADOW_FILTER_PCSS)
    {
        return GetSoftShadow(shadows, maps, ceilings, pointClamp, index, position, normal);
    }
    // Hard is one sample of radius 0.
    ShadowSample result;
    result.penumbra = 0.0;
    result.visibility = 1.0
        - GetOcclusion(shadows, maps, pointClamp, MakeShadowPlane(shadows, shadows.cascades[index], position, normal),
                       ALL_CASTERS, shadows.maxRadius, float(shadows.filterSampleCount));
    return result;
}

// 0: the Sun is hidden. 1: all of it is seen. position: world space, relative to the camera. normal: the geometric one of
// the side that is seen: with the one of shading, the bias would have the relief of a normal map.
//
// shadingNormal: only for the triangles that the light grazes or does not see. A curved surface has them where its shading
// says that there is still light, and to darken them would draw the triangles in the edge of the light. There, the plane is
// the one of the smooth surface, and the map says what is really hidden.
// Source of the problem: Hanika, "Hacking the Shadow Terminator", Ray Tracing Gems II, 2021.
ShadowSample GetSunShadow(ShadowConstants shadows, ShadowMapPair maps, Texture2DArray<float> ceilings,
                          SamplerState pointClamp, float3 position, float3 normal, float3 shadingNormal)
{
    ShadowSample result;
    result.visibility = 1.0;
    result.penumbra = 0.0;
    const CascadeChoice choice = ChooseCascade(shadows, length(position));
    if (choice.index >= shadows.cascadeCount)
    {
        return result;
    }
    const bool isLast = choice.index + 1 == shadows.cascadeCount;
    float3 lightNormal = ToLightSpace(shadows, normal);
    if (lightNormal.z < shadows.grazingCosine)
    {
        const float3 smooth = ToLightSpace(shadows, shadingNormal);
        lightNormal = smooth.z > lightNormal.z ? smooth : lightNormal;
    }
    // Behind the surface there is no light, and a map could not tell.
    float visibility = 0.0;
    float next = isLast ? 1.0 : 0.0;
    if (lightNormal.z > 0.0)
    {
        const float3 lightPosition = ToLightSpace(shadows, position);
        const float grazing = saturate(lightNormal.z / shadows.grazingCosine);
        const ShadowSample first =
            GetCascadeShadow(shadows, maps, ceilings, pointClamp, choice.index, lightPosition, lightNormal);
        visibility = grazing * first.visibility;
        result.penumbra = first.penumbra;
        if (choice.blend > 0.0 && !isLast)
        {
            const ShadowSample second =
                GetCascadeShadow(shadows, maps, ceilings, pointClamp, choice.index + 1, lightPosition, lightNormal);
            next = grazing * second.visibility;
        }
    }
    result.visibility = lerp(visibility, next, choice.blend);
    return result;
}

float GetSunVisibility(ShadowConstants shadows, ShadowMapPair maps, Texture2DArray<float> ceilings,
                       SamplerState pointClamp, float3 position, float3 normal, float3 shadingNormal)
{
    return GetSunShadow(shadows, maps, ceilings, pointClamp, position, normal, shadingNormal).visibility;
}

#endif // REALITY_SHADOWS_CASCADED_SHADOWS_HLSLI
