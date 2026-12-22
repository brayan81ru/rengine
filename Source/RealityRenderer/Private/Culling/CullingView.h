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
// objects for their outline and, in the future, each shadow map.
//
// The space is always the one relative to the camera of the frame, whatever the view.
struct CullingView
{
    glm::mat4 viewProjection{1.0f}; // Relative to clip.
    float errorScale = 1.0f; // LodMetric::GetErrorScale, for the camera also in shadows: the same detail in both.
    float minDistance = 0.1f; // Meters. CameraProxy::nearPlane.
    std::int32_t forcedLod = -1; // Negative: by its error.
    std::uint32_t requiredFlags = 0; // Of GpuInstanceData, besides kFlagActive.
    bool isFrustumCulling = true;
    bool isUsingClusters = false; // Otherwise, every instance is drawn with its LODs.

    // The main view. extent: of the image.
    static CullingView FromCamera(const RelativeCamera& camera, float nearPlane, rhi::Extent2D extent,
                                  const CullingSettings& settings, bool isUsingClusters) noexcept;

    // The same view and detail, only for the selected objects and without rejecting what is hidden: those which the
    // outline needs, with exactly the same depth.
    CullingView ForSelection() const noexcept;

    // slotCount: GpuScene::GetSlotCount. hzb: ignored if it is not valid. isDeferring: the first of two passes.
    CullingConstants MakeConstants(std::uint32_t slotCount, const HzbView& hzb, bool isDeferring) const noexcept;
};

} // namespace reality::renderer
