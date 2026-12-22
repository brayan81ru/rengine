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
};

#endif // REALITY_SCENE_VIEW_HLSLI
