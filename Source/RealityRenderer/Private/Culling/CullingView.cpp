#include "Culling/CullingView.h"

#include "Culling/CullingSettings.h"
#include "Culling/LodMetric.h"
#include "ShaderTypes/GpuInstanceData.h"

#include <RealityCore/Math/Frustum.h>
#include <RealityRenderer/Scene/RelativeCamera.h>

#include <algorithm>

namespace reality::renderer
{

static_assert(CullingConstants::kPlaneCount == core::Frustum::kPlaneCount);

CullingView CullingView::FromCamera(const RelativeCamera& camera, float nearPlane, rhi::Extent2D extent,
                                    const CullingSettings& settings, bool isUsingClusters) noexcept
{
    CullingView view;
    view.viewProjection = camera.viewProjection;
    view.errorScale = LodMetric::GetErrorScale(camera.projection, extent.height, settings.maxErrorPixels);
    view.minDistance = nearPlane;
    view.forcedLod = settings.forcedLod;
    view.isFrustumCulling = settings.isFrustumCulling;
    view.isUsingClusters = isUsingClusters;
    return view;
}

CullingView CullingView::ForSelection() const noexcept
{
    CullingView view = *this;
    view.requiredFlags |= GpuInstanceData::kFlagSelected;
    return view;
}

CullingView CullingView::ForShadowMap(const glm::mat4& viewProjection, float maxError, std::uint32_t requiredFlags,
                                      const CullingSettings& settings, bool isUsingClusters) noexcept
{
    CullingView view;
    view.viewProjection = viewProjection;
    view.errorScale = kFarthest / maxError;
    view.minDistance = kFarthest;
    view.forcedLod = settings.forcedLod;
    view.requiredFlags = requiredFlags;
    view.isFrustumCulling = settings.isFrustumCulling;
    view.isUsingClusters = isUsingClusters;
    return view;
}

CullingView CullingView::ForPunctualShadow(const glm::mat4& viewProjection, const glm::vec3& light, float nearPlane,
                                           float errorScale, std::uint32_t requiredFlags,
                                           const CullingSettings& settings, bool isUsingClusters) noexcept
{
    CullingView view;
    view.viewProjection = viewProjection;
    view.errorScale = errorScale;
    view.minDistance = nearPlane;
    view.forcedLod = settings.forcedLod;
    view.requiredFlags = requiredFlags;
    view.isFrustumCulling = settings.isFrustumCulling;
    view.isUsingClusters = isUsingClusters;
    view.viewpoint = light;
    return view;
}

CullingConstants CullingView::MakeConstants(std::uint32_t slotCount, const HzbView& hzb,
                                            bool isDeferring) const noexcept
{
    CullingConstants constants;
    constants.viewProjection = viewProjection;
    std::ranges::copy(core::Frustum(viewProjection).GetPlanes(), constants.frustumPlanes);
    constants.errorScale = errorScale;
    constants.minDistance = minDistance;
    constants.viewpoint = viewpoint;
    constants.instanceCount = slotCount;
    constants.forcedLod = forcedLod;
    constants.requiredFlags = requiredFlags | GpuInstanceData::kFlagActive;
    constants.options = (isFrustumCulling ? CullingConstants::kOptionFrustum : 0u)
        | (isUsingClusters ? CullingConstants::kOptionClusters : 0u);
    if (hzb.IsValid())
    {
        constants.hzbViewProjection = hzb.viewProjection;
        constants.hzbDepthExtent =
            glm::vec2(static_cast<float>(hzb.depthExtent.width), static_cast<float>(hzb.depthExtent.height));
        constants.options |=
            CullingConstants::kOptionOcclusion | (isDeferring ? CullingConstants::kOptionDefer : 0u);
    }
    return constants;
}

} // namespace reality::renderer
