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

// The visibility in one cascade. position and normal: in the axes of the light, and normal.z > 0.
float GetCascadeVisibility(ShadowConstants shadows, Texture2DArray<float> maps, SamplerState pointClamp, uint index,
                           float3 position, float3 normal)
{
    const ShadowCascadeData cascade = shadows.cascades[index];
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
    return SampleShadow(maps, pointClamp, cascade.slice, shadows.resolution, plane, 0.0);
}

// 0: the Sun is hidden. 1: all of it is seen. position: world space, relative to the camera. normal: the geometric one of
// the side that is seen: with the one of shading, the bias would have the relief of a normal map.
//
// shadingNormal: only for the triangles that the light grazes or does not see. A curved surface has them where its shading
// says that there is still light, and to darken them would draw the triangles in the edge of the light. There, the plane is
// the one of the smooth surface, and the map says what is really hidden.
// Source of the problem: Hanika, "Hacking the Shadow Terminator", Ray Tracing Gems II, 2021.
float GetSunVisibility(ShadowConstants shadows, Texture2DArray<float> maps, SamplerState pointClamp, float3 position,
                       float3 normal, float3 shadingNormal)
{
    const CascadeChoice choice = ChooseCascade(shadows, length(position));
    if (choice.index >= shadows.cascadeCount)
    {
        return 1.0;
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
        visibility = grazing * GetCascadeVisibility(shadows, maps, pointClamp, choice.index, lightPosition, lightNormal);
        if (choice.blend > 0.0 && !isLast)
        {
            next = grazing
                * GetCascadeVisibility(shadows, maps, pointClamp, choice.index + 1, lightPosition, lightNormal);
        }
    }
    return lerp(visibility, next, choice.blend);
}

#endif // REALITY_SHADOWS_CASCADED_SHADOWS_HLSLI
