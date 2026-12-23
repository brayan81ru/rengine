#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// CullingConstants of Shaders/Culling/Culling.hlsli, a constant buffer. See ViewConstants. CullingView::MakeConstants
// fills it.
struct CullingConstants
{
    static constexpr std::uint32_t kPlaneCount = 6; // core::Frustum::kPlaneCount.

    static constexpr std::uint32_t kOptionFrustum = 1u << 0;
    static constexpr std::uint32_t kOptionOcclusion = 1u << 1; // Test against the HZB.
    static constexpr std::uint32_t kOptionDefer = 1u << 2; // What the HZB hides goes to the deferred list.
    static constexpr std::uint32_t kOptionClusters = 1u << 3; // Obey GpuInstanceData::kFlagClusters.

    // From the space relative to the camera of this frame, by columns.
    glm::mat4 viewProjection{1.0f}; // To the clip space of what is drawn.
    glm::mat4 hzbViewProjection{1.0f}; // To the one of the depth from which the HZB was made. HzbView::viewProjection.
    glm::vec4 frustumPlanes[kPlaneCount] = {}; // core::Frustum::GetPlanes.

    glm::vec2 hzbDepthExtent{1.0f}; // Pixels of that depth.
    float errorScale = 1.0f; // LodMetric::GetErrorScale.
    float minDistance = 0.1f; // Meters. CameraProxy::nearPlane.

    std::uint32_t instanceCount = 0; // GpuScene::GetSlotCount.
    std::int32_t forcedLod = -1; // Negative: by its error.
    std::uint32_t requiredFlags = 0; // Of GpuInstanceData: the instances without all of them are not of this view.
    std::uint32_t options = 0;

    glm::vec3 viewpoint{0.0f}; // CullingView::viewpoint: the distance of the level of detail is measured from it.
    float reserved0 = 0.0f;
};

static_assert(sizeof(CullingConstants) == 272);

} // namespace reality::renderer
