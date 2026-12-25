// The views of r.Debug.View that trace a ray from the camera through each pixel: renderer::RayTracingDebugPass.
#include "Common/Fullscreen.hlsli"
#include "Common/Srgb.hlsli"
#include "RayTracing/RayScene.hlsli"

// ShaderTypes/RayTracingDebugConstants.h, where each field is explained: the build fails if their layouts differ.
struct RayTracingDebugConstants
{
    uint view;
    uint isOutputSrgb;
    float receiverError;
    float coneSpread;
};
[[vk::push_constant]] RayTracingDebugConstants g_Constants;

[[vk::binding(18, SCENE_PASS_SET)]] Texture2D<float> g_Depth;
[[vk::binding(19, SCENE_PASS_SET)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> g_Traced;

// Of the second pass, which has no other set.
[[vk::binding(16, SCENE_SET)]] Texture2D<float4> g_Source;

// The values of renderer::SceneDebugView.
static const uint VIEW_RAY_TRACED_BASE_COLOR = 18;

static const uint GROUP_SIZE = 8; // kGroupSize of RayTracingDebugPass.cpp.
static const float MAX_DISTANCE = 1.0e27; // The far plane of raster is at infinity.

// What two exact images of the same triangle may differ, as part of the distance: the rounding of the positions and of
// the depth, and the subpixel grid to which raster moves the vertices, which Vulkan only asks to have 4 bits. Usual GPUs
// have 8.
static const float ROUNDING_ERROR = 1.0e-6;
static const float SUBPIXEL_ERROR = 1.0 / 256.0;

static const float3 NEARER_COLOR = float3(1.0, 0.0, 0.0);
static const float3 FARTHER_COLOR = float3(0.0, 0.0, 1.0);

// rasterDistance: 0 if there is no geometry. normal: of the triangle that the ray hits.
float3 GetDifferenceColor(bool isHit, float distance, float3 normal, float3 direction, float rasterDistance)
{
    if (!isHit)
    {
        return rasterDistance > 0.0 ? FARTHER_COLOR : 0.0;
    }
    if (rasterDistance <= 0.0)
    {
        return NEARER_COLOR;
    }
    // The error is a distance between surfaces. Along a ray that grazes them it is much longer, so what is compared is how
    // far the point of raster is from the plane of the triangle.
    const float facing = abs(dot(normal, direction));
    const float allowed = rasterDistance
        * (g_Constants.receiverError + g_Constants.coneSpread * SUBPIXEL_ERROR + ROUNDING_ERROR);
    if (abs(distance - rasterDistance) * facing > allowed)
    {
        return distance < rasterDistance ? NEARER_COLOR : FARTHER_COLOR;
    }
    return lerp(0.2, 0.6, facing); // Only to recognize the scene.
}

[numthreads(GROUP_SIZE, GROUP_SIZE, 1)]
void traceCS(uint3 id : SV_DispatchThreadID)
{
    uint2 size;
    g_Traced.GetDimensions(size.x, size.y);
    if (any(id.xy >= size))
    {
        return;
    }
    const float4 pixelRay = GetPixelRay(g_View, float2(id.xy) + 0.5);
    RayDesc ray;
    ray.Origin = 0.0; // The camera.
    ray.Direction = normalize(pixelRay.xyz);
    ray.TMin = length(GetPositionOnRay(pixelRay, 1.0)); // The near plane.
    ray.TMax = MAX_DISTANCE;

    // Every triangle is a candidate, to reject back faces, as raster does. The rays of the image do not need it.
    RayQuery<RAY_FLAG_FORCE_NON_OPAQUE> query;
    query.TraceRayInline(g_SceneTlas, RAY_FLAG_NONE, RAY_MASK_ALL, ray);
    while (query.Proceed())
    {
        const RayHit hit = CANDIDATE_RAY_HIT(query);
        const uint block = LoadRayDraw(hit).material * MATERIAL_BLOCK_ALIGNMENT;
        const bool isTwoSided = (LoadMaterialHeader(block).flags & MATERIAL_FLAG_TWO_SIDED) != 0;
        if ((isTwoSided || query.CandidateTriangleFrontFace())
            && IsRayCandidateSolid(hit, ray.Direction, query.CandidateTriangleRayT() * g_Constants.coneSpread))
        {
            query.CommitNonOpaqueTriangleHit();
        }
    }

    const bool isHit = query.CommittedStatus() == COMMITTED_TRIANGLE_HIT;
    RaySurface surface = (RaySurface)0;
    if (isHit)
    {
        surface = LoadRaySurface(COMMITTED_RAY_HIT(query), ray.Direction, query.CommittedRayT() * g_Constants.coneSpread);
    }
    float3 color = surface.baseColor;
    if (g_Constants.view != VIEW_RAY_TRACED_BASE_COLOR)
    {
        const float depth = g_Depth.Load(int3(id.xy, 0));
        const float rasterDistance = depth > 0.0 ? length(GetPositionOnRay(pixelRay, depth)) : 0.0;
        color = GetDifferenceColor(isHit, isHit ? query.CommittedRayT() : 0.0, surface.normal, ray.Direction,
                                   rasterDistance);
    }
    g_Traced[id.xy] = float4(color, 1.0);
}

FullscreenVaryings mainVS(uint vertex : SV_VertexID)
{
    return MakeFullscreenVertex(vertex, 0.0);
}

// As GBuffer/DebugView.hlsl: the nearest texel, and the curve of sRGB only for colors.
float4 mainPS(FullscreenVaryings input) : SV_Target0
{
    uint2 size;
    g_Source.GetDimensions(size.x, size.y);
    const float3 value = saturate(g_Source.Load(int3(min(uint2(input.uv * size), size - 1), 0)).rgb);
    const bool isColor = g_Constants.view == VIEW_RAY_TRACED_BASE_COLOR;
    if (g_Constants.isOutputSrgb != 0)
    {
        return float4(isColor ? value : SrgbToLinear(value), 1.0);
    }
    return float4(isColor ? LinearToSrgb(value) : value, 1.0);
}
