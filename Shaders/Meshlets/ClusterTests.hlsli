// The tests of the spheres of a hierarchy of clusters, in the space relative to the camera.
//
// Source: Karis, Stubbe and Wihlidal, "A Deep Dive into Nanite Virtualized Geometry", SIGGRAPH 2021.
#ifndef REALITY_MESHLETS_CLUSTER_TESTS_HLSLI
#define REALITY_MESHLETS_CLUSTER_TESTS_HLSLI

#include "Culling/Culling.hlsli"
#include "Culling/LodMetric.hlsli"
#include "Scene/Instance.hlsli"

// Of the size of the terms that are added, more than what the additions lose. See IsNodeAcceptable.
static const float CLUSTER_ROUNDING = 1e-6;

// The operations of TransformBounds. precise: the sphere of a cluster and the one of the group that it replaces have the
// same bits, and so must have the result, whatever the shader.
float3 TransformSphereCenter(GpuInstanceData instance, float3 translation, float3 center)
{
    precise float3 result;
    for (uint row = 0; row < 3; ++row)
    {
        const float3 axes = instance.localToWorld[row].xyz;
        result[row] = axes.x * center.x + axes.y * center.y + axes.z * center.z + translation[row];
    }
    return result;
}

// Whether the error of a group, or of a cluster, is acceptable on the screen. Both use this function.
bool IsErrorAcceptable(CullingConstants culling, GpuInstanceData instance, float3 translation, float3 center,
                       float radius, float error)
{
    precise const float scaledRadius = radius * instance.maxScale;
    precise const float3 relative = TransformSphereCenter(instance, translation, center) - culling.viewpoint;
    const float distance = GetLodDistance(relative, scaledRadius, culling.minDistance);
    return IsLodAcceptable(error, instance.maxScale, culling.errorScale, distance);
}

// The same for a node, which discards everything below it. Its sphere contains those of its groups, but the rounding may
// put it farther than one of them: where the last bits decide, it is not acceptable, and each group decides.
bool IsNodeAcceptable(CullingConstants culling, GpuInstanceData instance, float3 translation, float3 center,
                      float radius, float error)
{
    const float3 relative = TransformSphereCenter(instance, translation, center) - culling.viewpoint;
    const float scaledRadius = radius * instance.maxScale;
    const float slack = CLUSTER_ROUNDING
        * (dot(abs(translation), 1.0) + dot(abs(culling.viewpoint), 1.0) + dot(abs(relative), 1.0) + scaledRadius
           + length(center) * instance.maxScale);
    const float distance = max(length(relative) - scaledRadius - slack, culling.minDistance);
    return IsLodAcceptable(error * (1.0 + CLUSTER_ROUNDING), instance.maxScale, culling.errorScale, distance);
}

// The box of the sphere.
CullingBounds GetSphereBounds(GpuInstanceData instance, float3 translation, float3 center, float radius)
{
    CullingBounds bounds;
    bounds.center = TransformSphereCenter(instance, translation, center);
    bounds.extents = radius * instance.maxScale;
    return bounds;
}

bool IsSphereInView(CullingConstants culling, GpuInstanceData instance, float3 translation, float3 center, float radius)
{
    return (culling.options & CULLING_OPTION_FRUSTUM) == 0
        || IsInFrustum(culling.frustumPlanes, GetSphereBounds(instance, translation, center, radius));
}

#endif // REALITY_MESHLETS_CLUSTER_TESTS_HLSLI
