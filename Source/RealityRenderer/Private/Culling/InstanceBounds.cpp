#include "Culling/InstanceBounds.h"

#include "Culling/CullingView.h"
#include "Culling/LodMetric.h"
#include "GpuScene/GpuMesh.h"
#include "ShaderTypes/GpuInstanceData.h"

#include <RealityCore/Formats/MeshFormat.h>
#include <RealityCore/Math/Frustum.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>

namespace reality::renderer
{

InstanceBounds InstanceBounds::From(const GpuInstanceData& instance, const glm::vec4& translation) noexcept
{
    InstanceBounds bounds;
    for (int row = 0; row < 3; ++row)
    {
        const glm::vec3 axes(instance.localToWorld[row]);
        bounds.center[row] = glm::dot(axes, instance.boundsCenter) + translation[row];
        bounds.extents[row] = glm::dot(glm::abs(axes), instance.boundsExtents);
    }
    return bounds;
}

bool InstanceBounds::IsInFrustum(const core::Frustum& frustum) const noexcept
{
    return std::ranges::all_of(frustum.GetPlanes(), [this](const glm::vec4& plane) {
        const glm::vec3 normal(plane);
        return glm::dot(normal, center) + glm::dot(glm::abs(normal), extents) + plane.w >= 0.0f;
    });
}

std::uint32_t InstanceBounds::ChooseLod(const GpuMesh& mesh, const GpuInstanceData& instance,
                                        const CullingView& view) const noexcept
{
    const std::size_t count = std::min<std::size_t>(mesh.lods.size(), core::MeshFormat::kMaxLodCount);
    if (view.forcedLod >= 0)
    {
        return static_cast<std::uint32_t>(std::min(static_cast<std::size_t>(view.forcedLod), count - 1));
    }
    std::array<float, core::MeshFormat::kMaxLodCount> errors{};
    for (std::size_t i = 0; i < count; ++i)
    {
        errors[i] = mesh.lods[i].error;
    }
    const float radius = glm::length(instance.boundsExtents) * instance.maxScale;
    const float distance = LodMetric::GetDistance(center - view.viewpoint, radius, view.minDistance);
    return LodMetric::SelectLod(std::span(errors).first(count), instance.maxScale, view.errorScale, distance);
}

} // namespace reality::renderer
