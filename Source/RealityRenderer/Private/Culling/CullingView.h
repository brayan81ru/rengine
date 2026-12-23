#pragma once

#include "Hzb/HzbView.h"
#include "ShaderTypes/CullingConstants.h"

#include <RealityCore/Math/Glm.h>
#include <RealityRHI/Platform/Extent2D.h>

#include <cstdint>

namespace reality::renderer
{

struct CullingSettings;
struct RelativeCamera;

// From where, and with which rules, the objects of GpuScene are chosen. A frame has several: the main view, the selected
// objects for their outline and each shadow map.
//
// The space is always the one relative to the camera of the frame, whatever the view.
struct CullingView
{
    glm::mat4 viewProjection{1.0f}; // Relative to clip.
    float errorScale = 1.0f; // LodMetric::GetErrorScale. See ForShadowMap.
    float minDistance = 0.1f; // Meters. CameraProxy::nearPlane. See ForShadowMap.
    std::int32_t forcedLod = -1; // Negative: by its error.
    std::uint32_t requiredFlags = 0; // Of GpuInstanceData, besides kFlagActive.
    bool isFrustumCulling = true;
    bool isUsingClusters = false; // Otherwise, every instance is drawn with its LODs.

    // From where the distance of the level of detail is measured, in the relative space. The camera, except in
    // ForPunctualShadow. MakeConstants gives it to the shaders.
    glm::vec3 viewpoint{0.0f};

    // The main view. extent: of the image.
    static CullingView FromCamera(const RelativeCamera& camera, float nearPlane, rhi::Extent2D extent,
                                  const CullingSettings& settings, bool isUsingClusters) noexcept;

    // The same view and detail, only for the selected objects and without rejecting what is hidden: those which the
    // outline needs, with exactly the same depth.
    CullingView ForSelection() const noexcept;

    // A shadow map, orthographic or not. viewProjection: from the relative space to the clip space of the map.
    // maxError: meters that the surface of a mesh may be from its place, whatever its distance: a fraction of a texel. The
    // detail does not depend on the camera, so a cached map is always right. The shaders are the same: with a
    // minDistance of kFarthest, every distance is that one, and errorScale is kFarthest / maxError.
    // requiredFlags: GpuInstanceData::kFlagStaticCaster or kFlagMovableCaster.
    static constexpr float kFarthest = 1.0e6f; // Meters: farther than anything.
    static CullingView ForShadowMap(const glm::mat4& viewProjection, float maxError, std::uint32_t requiredFlags,
                                    const CullingSettings& settings, bool isUsingClusters) noexcept;

    // A face of the shadow of a point or spot light, whose texels are larger the farther they are from it: the detail
    // comes from the distance to the light, and not to the camera. So it is the same in every face, and a cached map is
    // always right. light: its position, relative. nearPlane: of LocalShadowShape.
    // errorScale: focal * sqrt(1 + 2 * tanHalfAngle^2) / maxErrorTexels, see LocalShadowLayout::GetFocal. The root is
    // because the distance along the axis, which gives the size of a texel, is less than the real one in the corners.
    static CullingView ForPunctualShadow(const glm::mat4& viewProjection, const glm::vec3& light, float nearPlane,
                                         float errorScale, std::uint32_t requiredFlags, const CullingSettings& settings,
                                         bool isUsingClusters) noexcept;

    // slotCount: GpuScene::GetSlotCount. hzb: ignored if it is not valid. isDeferring: the first of two passes.
    CullingConstants MakeConstants(std::uint32_t slotCount, const HzbView& hzb, bool isDeferring) const noexcept;
};

} // namespace reality::renderer
