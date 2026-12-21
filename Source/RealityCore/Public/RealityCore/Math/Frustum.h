#pragma once

#include <RealityCore/Math/Aabb.h>
#include <RealityCore/Math/Glm.h>

#include <array>
#include <cstddef>

namespace reality::core
{

// Six planes extracted from a view-projection matrix, in the space that matrix transforms from.
// Pass the origin-relative matrix: a float frustum in absolute world space has no precision.
// Source: Gribb and Hartmann, "Fast Extraction of Viewing Frustum Planes from the
// World-View-Projection Matrix", 2001, for clip depth in [0, 1].
//
// A value type: no ownership; immutable, so it may be read from any thread.
class Frustum
{
public:
    static constexpr std::size_t kPlaneCount = 6;

    // Accepts normal and reversed depth, and an infinite far plane, whose plane degenerates and is
    // stored as (0, 0, 0, 1) so that it never rejects anything.
    explicit Frustum(const glm::mat4& viewProjection) noexcept;

    // xyz: unit normal pointing inwards; w: distance. Inside if dot(xyz, p) + w >= 0.
    // Order: left, right, bottom, top, depth 0, depth 1. Uploadable to the GPU as is.
    const std::array<glm::vec4, kPlaneCount>& GetPlanes() const noexcept { return m_planes; }

    // Conservative: true for everything visible, and for some boxes outside but near a corner.
    // False for an empty box.
    bool Intersects(const Aabb& box) const noexcept;

    bool IntersectsSphere(const glm::vec3& center, float radius) const noexcept;

private:
    std::array<glm::vec4, kPlaneCount> m_planes;
};

} // namespace reality::core
