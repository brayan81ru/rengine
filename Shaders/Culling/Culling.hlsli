#ifndef REALITY_CULLING_CULLING_HLSLI
#define REALITY_CULLING_CULLING_HLSLI

static const uint CULLING_PLANE_COUNT = 6; // CullingConstants::kPlaneCount.

// ShaderTypes/CullingConstants.h, where each field is explained: the build fails if their layouts differ. Space relative
// to the camera of the frame.
struct CullingConstants
{
    float4x4 viewProjection;
    float4x4 hzbViewProjection;
    float4 frustumPlanes[CULLING_PLANE_COUNT]; // Towards the inside. Not normalized: only the sign is used.
    float2 hzbDepthExtent;
    float errorScale;
    float minDistance;
    uint instanceCount;
    int forcedLod;
    uint requiredFlags;
    uint options;
    float3 viewpoint;
    float reserved0;
};

// The constants of CullingConstants. kOptionDefer is not needed: the shaders of the first phase always defer.
static const uint CULLING_OPTION_FRUSTUM = 1u << 0;
static const uint CULLING_OPTION_OCCLUSION = 1u << 1;
static const uint CULLING_OPTION_CLUSTERS = 1u << 3;

// A box with the axes of the world, relative to the camera.
struct CullingBounds
{
    float3 center;
    float3 extents;
};

// The box that contains the one of the mesh, given by its center and half of its size.
// Source: Arvo, "Transforming Axis-Aligned Bounding Boxes", Graphics Gems, 1990.
CullingBounds TransformBounds(float4 rows[3], float3 translation, float3 center, float3 extents)
{
    // The same operations, and in the same order, as renderer::CpuCulling.
    precise CullingBounds bounds;
    for (uint row = 0; row < 3; ++row)
    {
        const float3 axes = rows[row].xyz;
        bounds.center[row] = axes.x * center.x + axes.y * center.y + axes.z * center.z + translation[row];
        bounds.extents[row] = abs(axes.x) * extents.x + abs(axes.y) * extents.y + abs(axes.z) * extents.z;
    }
    return bounds;
}

// False only if the whole box is behind one of the planes: the corner furthest along its normal is.
// Source: Assarsson and Moller, "Optimized View Frustum Culling Algorithms for Bounding Boxes", 2000.
bool IsInFrustum(float4 planes[CULLING_PLANE_COUNT], CullingBounds bounds)
{
    bool isInside = true;
    for (uint i = 0; i < CULLING_PLANE_COUNT; ++i)
    {
        const float3 n = planes[i].xyz;
        const float3 c = bounds.center;
        const float3 e = bounds.extents;
        precise const float distance = (n.x * c.x + n.y * c.y + n.z * c.z)
            + (abs(n.x) * e.x + abs(n.y) * e.y + abs(n.z) * e.z) + planes[i].w;
        isInside = isInside && distance >= 0.0;
    }
    return isInside;
}

#endif // REALITY_CULLING_CULLING_HLSLI
