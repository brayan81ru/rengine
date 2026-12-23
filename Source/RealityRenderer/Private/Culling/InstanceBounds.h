#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::core
{
class Frustum;
}

namespace reality::renderer
{

struct CullingView;
struct GpuInstanceData;
struct GpuMesh;

// The bounds of an instance of GpuScene relative to the camera, a box with the axes of the world, and what the CPU
// decides with them: CpuCulling and TranslucentDrawList. The same operations as Shaders/Culling/Culling.hlsli.
//
// A value type. Pure functions.
struct InstanceBounds
{
    glm::vec3 center{0.0f};
    glm::vec3 extents{0.0f};

    // translation: of GpuScene::GetTranslations.
    static InstanceBounds From(const GpuInstanceData& instance, const glm::vec4& translation) noexcept;

    // Tests the corner furthest along the normal of each plane, as core::Frustum::Intersects.
    bool IsInFrustum(const core::Frustum& frustum) const noexcept;

    // Index in GpuMesh::lods: the forced one of the view, or the one that LodMetric chooses.
    std::uint32_t ChooseLod(const GpuMesh& mesh, const GpuInstanceData& instance, const CullingView& view) const noexcept;
};

} // namespace reality::renderer
