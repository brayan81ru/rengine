#ifndef REALITY_SCENE_VIEW_HLSLI
#define REALITY_SCENE_VIEW_HLSLI

// ShaderTypes/ViewConstants.h, where each field is explained: the build fails if their layouts differ. Space relative
// to the camera, which is at the origin.
struct ViewConstants
{
    float4x4 viewProjection; // clip = mul(viewProjection, position).
    float4x4 inverseViewProjection;
    float2 extent;
    float2 inverseExtent;
    float nearPlane;
    float exposure;
    float2 jitter; // Of viewProjection, in pixels.
    float4x4 previousViewProjection; // From this space to the clip space of the previous frame, without jitter.
};

// The ray from the camera through a pixel, as SV_Position. It is the point where it crosses the near plane, of depth 1,
// in homogeneous coordinates: see ViewConstants::inverseViewProjection.
float4 GetPixelRay(ViewConstants view, float2 pixel)
{
    const float2 ndc = pixel * view.inverseExtent * float2(2.0, -2.0) + float2(-1.0, 1.0);
    return mul(view.inverseViewProjection, float4(ndc, 1.0, 1.0));
}

// The point of the ray with that depth, relative to the camera.
float3 GetPositionOnRay(float4 ray, float depth)
{
    return ray.xyz / (ray.w * depth);
}

#endif // REALITY_SCENE_VIEW_HLSLI
