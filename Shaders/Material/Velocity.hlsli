// The motion of a pixel since the previous frame, as the G-buffer stores it. See renderer::GBuffer.
#ifndef REALITY_MATERIAL_VELOCITY_HLSLI
#define REALITY_MATERIAL_VELOCITY_HLSLI

#include "Scene/MeshVertex.hlsli"

// xy: the place of the surface in the previous frame minus its place now, as part of the image and without the jitter.
// z: its depth in the previous frame, along the view direction, in meters. 0 if it was behind the camera.
float4 GetVelocity(MeshVaryings varyings)
{
    const float2 uv = (varyings.position.xy - g_View.jitter) * g_View.inverseExtent;
    const float w = varyings.previousClip.z;
    if (w <= 0.0)
    {
        return 0.0;
    }
    const float2 previousUv = varyings.previousClip.xy / w * float2(0.5, -0.5) + 0.5;
    return float4(previousUv - uv, w, 0.0);
}

#endif // REALITY_MATERIAL_VELOCITY_HLSLI
