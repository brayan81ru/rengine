// One ray from each pixel towards a point of the disc of the Sun: renderer::RayTracedShadows. The result is noisy, and
// the next passes clean it.
#include "Common/Octahedral.hlsli"
#include "GBuffer/GeometricNormal.hlsli"
#include "RayTracing/RayScene.hlsli"
#include "RayTracing/Shadows/RayShadow.hlsli"

[[vk::push_constant]] RayShadowConstants g_Constants;

[[vk::binding(18, SCENE_PASS_SET)]] Texture2D<float> g_Depth;
[[vk::binding(19, SCENE_PASS_SET)]] Texture2D<float2> g_Normal;
// x: 1 if the ray reaches the Sun. y: radius of the penumbra in meters where it does not, or NOT_FACING.
[[vk::binding(20, SCENE_PASS_SET)]] [[vk::image_format("unknown")]] RWTexture2D<float2> g_Trace;

static const float MAX_DISTANCE = 10000.0;
// Of the start of a ray along the normal, besides ViewConstants::receiverError: meters, and part of the distance to
// the camera, for the rounding of the positions.
static const float MIN_OFFSET = 0.001;
static const float RELATIVE_OFFSET = 1.0e-4;

[numthreads(GROUP_SIZE, GROUP_SIZE, 1)]
void mainCS(uint3 id : SV_DispatchThreadID)
{
    uint2 size;
    g_Trace.GetDimensions(size.x, size.y);
    if (any(id.xy >= size))
    {
        return;
    }
    const int2 pixel = int2(id.xy);
    const float depth = g_Depth.Load(int3(pixel, 0));
    if (depth == 0.0)
    {
        g_Trace[id.xy] = float2(1.0, 0.0);
        return;
    }
    const float2 center = float2(pixel) + 0.5;
    const float3 position = GetPositionOnRay(GetPixelRay(g_View, center), depth);
    const float3 shadingNormal = DecodeOctahedral(g_Normal.Load(int3(pixel, 0)) * 2.0 - 1.0);
    // The shading gives nothing of the light there.
    if (dot(shadingNormal, g_Constants.toLight) <= 0.0)
    {
        g_Trace[id.xy] = float2(0.0, NOT_FACING);
        return;
    }
    const float3 normal = GetGeometricNormal(g_View, g_Depth, pixel, depth, position, shadingNormal);
    const float distance = length(position);

    // A point of the disc, uniform in its area.
    const float2 offset = float2(InterleavedGradientNoise(center), InterleavedGradientNoise(center.yx + 37.0));
    const float2 u = GetR2Point(g_Constants.frame, offset);
    const float radius = sqrt(u.x) * g_Constants.tanAngularRadius;
    const float angle = 6.28318530718 * u.y;
    const float3 toLight = g_Constants.toLight;
    const float3 tangent = normalize(cross(toLight, abs(toLight.y) < 0.99 ? float3(0, 1, 0) : float3(1, 0, 0)));
    const float3 bitangent = cross(toLight, tangent);

    RayDesc ray;
    ray.Origin =
        position + normal * (distance * (g_Constants.receiverError + RELATIVE_OFFSET) + MIN_OFFSET);
    ray.Direction = normalize(toLight + radius * (cos(angle) * tangent + sin(angle) * bitangent));
    ray.TMin = 0.0;
    ray.TMax = MAX_DISTANCE;

    RayQuery<RAY_FLAG_NONE> query;
    // The closest hit and not the first one: it gives the width of the penumbra. Neither is the first one cheaper: in an RX
    // 7900 XTX, asking for it only in the middle of the shadows made the pass a half slower with the Sun at 5 degrees.
    query.TraceRayInline(g_SceneTlas, RAY_FLAG_NONE, RAY_MASK_CASTERS, ray);
    while (query.Proceed())
    {
        if (IsRayCandidateSolid(CANDIDATE_RAY_HIT(query), ray.Direction,
                                query.CandidateTriangleRayT() * g_Constants.coneSpread))
        {
            query.CommitNonOpaqueTriangleHit();
        }
    }
    if (query.CommittedStatus() != COMMITTED_TRIANGLE_HIT)
    {
        g_Trace[id.xy] = float2(1.0, 0.0);
        return;
    }
    g_Trace[id.xy] = float2(0.0, query.CommittedRayT() * g_Constants.tanAngularRadius);
}
