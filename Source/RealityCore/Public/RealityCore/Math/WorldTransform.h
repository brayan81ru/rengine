#pragma once

#include <RealityCore/Math/Aabb.h>
#include <RealityCore/Math/Glm.h>

namespace reality::core
{

// Position, rotation and scale in double precision. Applied to a point as scale, rotate, translate.
// It has no conversion to float: WorldOrigin is the only place that does it.
//
// A value type: no ownership; copies are independent across threads.
struct WorldTransform
{
    glm::dvec3 m_position{0.0};
    glm::dquat m_rotation = glm::dquat::wxyz(1.0, 0.0, 0.0, 0.0); // Must stay normalized.
    glm::dvec3 m_scale{1.0};

    // World transform of a child from its parent's world transform and its local one.
    // A rotated child of a non-uniformly scaled parent would need shear, which this type cannot
    // hold: rotations and scales are composed separately, as Unreal's FTransform does.
    static WorldTransform Compose(const WorldTransform& parent, const WorldTransform& local) noexcept;

    // Inverse of Compose: the local transform that places a child at world under parent.
    // No component of the parent's scale may be zero.
    static WorldTransform MakeLocal(const WorldTransform& parent, const WorldTransform& world) noexcept;

    glm::dvec3 TransformPoint(const glm::dvec3& point) const noexcept;

    // Smallest world box that contains the transformed local box. Empty in, empty out.
    WorldAabb TransformBounds(const Aabb& localBounds) const noexcept;
};

} // namespace reality::core
