#pragma once

#include <RealityCore/Math/Aabb.h>
#include <RealityCore/Math/Glm.h>
#include <RealityCore/Math/WorldTransform.h>
#include <RealityEditor/Picking/MeshHit.h>
#include <RealityEditor/Viewport/ViewportRay.h>

#include <optional>

namespace reality::core
{
class MeshView;
}

namespace reality::editor
{

// Distances from a ray to what is in the CPU. Pure math, in double. The ray goes to the space of the mesh, so scales that
// are negative or different in each axis are correct; with a zero in the scale there is no hit.
//
// Stateless; safe from any thread.
class MeshRaycaster
{
public:
    MeshRaycaster() = delete;

    // Meters in the world to the box, 0 if the ray starts inside. Empty: no hit.
    static std::optional<double> HitBounds(const ViewportRay& ray, const core::Aabb& bounds,
                                           const core::WorldTransform& transform) noexcept;

    // To the nearest triangle of the most detailed LOD, from both sides. It visits them all: only for the meshes whose box
    // is hit. Source: Moller and Trumbore, "Fast, Minimum Storage Ray/Triangle Intersection", 1997.
    static std::optional<MeshHit> HitTriangles(const ViewportRay& ray, const core::MeshView& mesh,
                                               const core::WorldTransform& transform) noexcept;
};

} // namespace reality::editor
