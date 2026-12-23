// renderer::LodMetric, where it is explained: the error on the screen of a simplified mesh. The same operations, in the
// same order, and precise, because the CPU and every shader have to agree.
//
// Source: Karis, Stubbe and Wihlidal, "A Deep Dive into Nanite Virtualized Geometry", SIGGRAPH 2021.
#ifndef REALITY_CULLING_LOD_METRIC_HLSLI
#define REALITY_CULLING_LOD_METRIC_HLSLI

static const float LOD_LARGEST_ERROR = 3.402823466e+38; // The largest float.

// To the nearest point of a sphere whose center is relative to CullingConstants::viewpoint.
float GetLodDistance(float3 center, float radius, float minDistance)
{
    precise const float distance = sqrt(center.x * center.x + center.y * center.y + center.z * center.z) - radius;
    return max(distance, minDistance);
}

bool IsLodAcceptable(float error, float maxScale, float errorScale, float distance)
{
    precise const float projected = error * maxScale * errorScale;
    return error < LOD_LARGEST_ERROR && projected <= LOD_LARGEST_ERROR && projected <= distance;
}

#endif // REALITY_CULLING_LOD_METRIC_HLSLI
