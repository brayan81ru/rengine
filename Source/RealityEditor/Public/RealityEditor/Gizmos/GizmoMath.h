#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityCore/Math/WorldTransform.h>
#include <RealityEditor/Gizmos/GizmoDelta.h>
#include <RealityEditor/Viewport/ViewportRay.h>

#include <optional>

namespace reality::editor
{

// The math of the gizmo. Pure and in double.
//
// Each tool changes only its part of the transform: a parent with a scale that is not uniform puts no shear in the rotation
// nor in the scale of its child, and what is not edited keeps its bits.
class GizmoMath
{
public:
    GizmoMath() = delete;

    // The point of the line that is nearest to the ray, as a distance along axis. Empty if they are almost parallel or it is
    // behind the camera. axis: normalized, as every direction here.
    static std::optional<double> ProjectOnAxis(const ViewportRay& ray, const glm::dvec3& origin,
                                               const glm::dvec3& axis) noexcept;

    static std::optional<glm::dvec3> HitPlane(const ViewportRay& ray, const glm::dvec3& origin,
                                              const glm::dvec3& normal) noexcept;

    // Degrees from a to b around axis, in (-180, 180]. Both, vectors from the center in the plane of the ring.
    static double GetAngle(const glm::dvec3& a, const glm::dvec3& b, const glm::dvec3& axis) noexcept;

    // The nearest multiple. The same value if step is not positive.
    static double Snap(double value, double step) noexcept;

    // The factors along the local axes that best stand for a scale of factor along those of the world, for an entity
    // turned by rotation: a transform has no shear. Each one is the diagonal of R^T diag(factor) R, the nearest diagonal
    // matrix, which is the average of factor weighted by the square of the components of the axis. Exact with turns of
    // 90 degrees and with a uniform factor.
    static glm::dvec3 GetLocalScale(const glm::dquat& rotation, const glm::dvec3& factor) noexcept;

    // The local transform that start, a local one, has after the drag. parent: the world transform of the parent, or the
    // identity. pivot: around which it turns and grows, in the world; its own position if the pivot is individual.
    //
    // scaleSnap: of the resulting scale, not of the factor. The sign of each axis never changes. The
    // offset to the pivot grows along delta.m_scaleAxes, by the factors snapped with the same step. Empty if the parent has a
    // zero in its scale and the position has to change.
    static std::optional<core::WorldTransform> Apply(const core::WorldTransform& start, const core::WorldTransform& parent,
                                                     const glm::dvec3& pivot, const GizmoDelta& delta,
                                                     double scaleSnap) noexcept;
};

} // namespace reality::editor
