#include "Culling/CullingSettings.h"
#include "Culling/CullingView.h"
#include "Culling/LodMetric.h"
#include "ShaderTypes/GpuInstanceData.h"

#include "../RealityRHI/Gpu/ScopedCVar.h"

#include <RealityCore/Math/Frustum.h>
#include <RealityRenderer/Scene/RelativeCamera.h>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

using namespace reality;
using namespace reality::renderer;

namespace
{

glm::mat4 MakeProjection(float focal)
{
    glm::mat4 projection(0.0f);
    projection[0][0] = focal * 0.5f;
    projection[1][1] = focal;
    projection[2][3] = -1.0f;
    projection[3][2] = 0.25f;
    return projection;
}

} // namespace

TEST_CASE("LodMetric: the error is the size in pixels of a segment that looks at the camera")
{
    // 1 cm at 10 m, with a field of view of 90 degrees and 1000 pixels: 0.5 pixels.
    const glm::mat4 projection = MakeProjection(1.0f);
    CHECK(LodMetric::GetErrorScale(projection, 1000, 1.0f) == 500.0f);
    CHECK(LodMetric::GetErrorScale(projection, 1000, 4.0f) == 125.0f);
    const float scale = LodMetric::GetErrorScale(projection, 1000, 0.5f);
    CHECK(LodMetric::IsAcceptable(0.0099f, 1.0f, scale, 10.0f));
    CHECK_FALSE(LodMetric::IsAcceptable(0.0101f, 1.0f, scale, 10.0f));
    CHECK_FALSE(LodMetric::IsAcceptable(0.0099f, 2.0f, scale, 10.0f));
    CHECK(LodMetric::IsAcceptable(0.0f, 1.0e6f, scale, 0.1f));
}

TEST_CASE("LodMetric: the distance is that of the nearest point, never behind the near plane")
{
    CHECK(LodMetric::GetDistance({0.0f, 3.0f, -4.0f}, 1.0f, 0.1f) == 4.0f);
    CHECK(LodMetric::GetDistance({0.0f, 3.0f, 4.0f}, 1.0f, 0.1f) == 4.0f); // Also behind the camera.
    CHECK(LodMetric::GetDistance({0.0f, 0.5f, 0.0f}, 1.0f, 0.1f) == 0.1f);
}

TEST_CASE("LodMetric: what has no error to compare is never acceptable")
{
    constexpr float kLargest = std::numeric_limits<float>::max();
    constexpr float kInfinity = std::numeric_limits<float>::infinity();
    CHECK_FALSE(LodMetric::IsAcceptable(kLargest, 1.0e-30f, 1.0f, 1.0e30f));
    CHECK_FALSE(LodMetric::IsAcceptable(kLargest / 2.0f, 100.0f, 1.0f, kInfinity));
    CHECK(LodMetric::IsAcceptable(1.0f, 1.0f, 1.0f, 1.0f));
}

TEST_CASE("LodMetric: the least detailed level that is acceptable")
{
    const std::array<float, 4> errors{0.0f, 0.01f, 0.01f, 0.5f};
    CHECK(LodMetric::SelectLod(errors, 1.0f, 500.0f, 1.0f) == 0);
    CHECK(LodMetric::SelectLod(errors, 1.0f, 500.0f, 5.0f) == 2);
    CHECK(LodMetric::SelectLod(errors, 2.0f, 500.0f, 5.0f) == 0);
    CHECK(LodMetric::SelectLod(errors, 1.0f, 500.0f, 249.0f) == 2);
    CHECK(LodMetric::SelectLod(errors, 1.0f, 500.0f, 251.0f) == 3);
    CHECK(LodMetric::SelectLod(std::span(errors).first(1), 1.0f, 500.0f, 1.0f) == 0);
    std::uint32_t previous = 0;
    for (float distance = 0.1f; distance < 1000.0f; distance *= 1.1f)
    {
        const std::uint32_t lod = LodMetric::SelectLod(errors, 1.0f, 500.0f, distance);
        CHECK(lod >= previous);
        previous = lod;
    }
    CHECK(previous == 3);
}

TEST_CASE("CullingSettings: the CVars are limited to their ranges")
{
    CHECK(CullingSettings::FromCVars().forcedLod == -1);
    CHECK(CullingSettings::FromCVars().maxErrorPixels == 1.0f);
    CHECK(CullingSettings::FromCVars().isFrustumCulling);
    const ScopedCVar lod("r.Mesh.Lod", std::int32_t{-7});
    const ScopedCVar culling("r.Culling.Frustum", false);
    ScopedCVar error("r.Mesh.MaxErrorPixels", 0.0f);
    CHECK(CullingSettings::FromCVars().forcedLod == -1);
    CHECK(CullingSettings::FromCVars().maxErrorPixels == 0.1f);
    CHECK_FALSE(CullingSettings::FromCVars().isFrustumCulling);
    error.Set(1.0e6f);
    CHECK(CullingSettings::FromCVars().maxErrorPixels == 100.0f);
    CHECK(CullingSettings::FromCVars(2).forcedLod == 2); // Of SceneViewSettings.
    CHECK(CullingSettings::FromCVars(-9).forcedLod == -1);
}

TEST_CASE("CullingView: of the camera, of the selection and as constants")
{
    RelativeCamera camera;
    camera.projection = MakeProjection(2.0f);
    camera.viewProjection = camera.projection;
    CullingSettings settings;
    settings.forcedLod = 2;
    settings.maxErrorPixels = 4.0f;
    const CullingView view = CullingView::FromCamera(camera, 0.25f, {1920, 1080}, settings, true);
    CHECK(view.viewProjection == camera.viewProjection);
    CHECK(view.errorScale == 2.0f * 540.0f / 4.0f);
    CHECK(view.minDistance == 0.25f);
    CHECK(view.requiredFlags == 0);

    const CullingView selection = view.ForSelection();
    CHECK(selection.requiredFlags == GpuInstanceData::kFlagSelected);
    CHECK(selection.errorScale == view.errorScale);
    CHECK(selection.isFrustumCulling);

    const CullingConstants constants = selection.MakeConstants(77, {}, true);
    CHECK(constants.instanceCount == 77);
    CHECK(constants.forcedLod == 2);
    CHECK(constants.requiredFlags == (GpuInstanceData::kFlagSelected | GpuInstanceData::kFlagActive));
    CHECK(constants.options == (CullingConstants::kOptionFrustum | CullingConstants::kOptionClusters));
    const core::Frustum frustum(camera.viewProjection);
    for (std::size_t i = 0; i < core::Frustum::kPlaneCount; ++i)
    {
        CHECK(constants.frustumPlanes[i] == frustum.GetPlanes()[i]);
    }

    HzbView hzb;
    hzb.texture = rendercore::RdgTextureId{3};
    hzb.viewProjection = glm::mat4(5.0f);
    hzb.depthExtent = {640, 480};
    const CullingConstants occluded = view.MakeConstants(1, hzb, true);
    CHECK((occluded.options & CullingConstants::kOptionOcclusion) != 0);
    CHECK((occluded.options & CullingConstants::kOptionDefer) != 0);
    CHECK(occluded.hzbViewProjection == hzb.viewProjection);
    CHECK(occluded.hzbDepthExtent == glm::vec2(640.0f, 480.0f));
    CHECK((view.MakeConstants(1, hzb, false).options & CullingConstants::kOptionDefer) == 0);
}
