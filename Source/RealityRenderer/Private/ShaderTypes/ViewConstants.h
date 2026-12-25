#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::renderer
{

// The camera of a frame in the GPU: ViewConstants of Shaders/Scene/View.hlsli, a constant buffer. Space relative to
// the camera, which is at the origin.
//
// The names and layouts of everything in ShaderTypes/ are those of HLSL. Whoever fills a struct checks it with the
// header that the shader cooker generates: static_assert(shaderlayout::<File>::<Struct>::Matches<T>()).
struct ViewConstants
{
    // Matrices are stored by columns, as GLM does and as HLSL reads them by default: clip = mul(m, position).
    glm::mat4 viewProjection{1.0f};

    // For the position of a pixel: p = mul(inverseViewProjection, float4(ndc, depth, 1)). With the infinite
    // projection of CameraProxy, the position is p.xyz / p.w, and p.xyz is always along the ray of the pixel, also
    // for the sky, where depth and p.w are 0.
    glm::mat4 inverseViewProjection{1.0f};

    glm::vec2 extent{1.0f}; // Of the image, in pixels.
    glm::vec2 inverseExtent{1.0f};
    float nearPlane = 0.1f; // Distance along the view direction = nearPlane / depth.
    float exposure = 1.0f; // RelativeCamera::exposure.
    glm::vec2 jitter{0.0f}; // That viewProjection has, in pixels. See TemporalJitter.

    // From the space of this frame to the clip space of the previous one, without jitter. Without a previous frame, the
    // viewProjection of this one without jitter.
    glm::mat4 previousViewProjection{1.0f};
};

} // namespace reality::renderer
