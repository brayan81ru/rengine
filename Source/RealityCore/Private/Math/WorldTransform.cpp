#include <RealityCore/Math/WorldTransform.h>

#include <RealityCore/Assert/Assert.h>

#include <glm/gtc/quaternion.hpp>

namespace reality::core
{

WorldTransform WorldTransform::Compose(const WorldTransform& parent, const WorldTransform& local) noexcept
{
    WorldTransform world;
    world.m_position = parent.TransformPoint(local.m_position);
    world.m_rotation = glm::normalize(parent.m_rotation * local.m_rotation);
    world.m_scale = parent.m_scale * local.m_scale;
    return world;
}

WorldTransform WorldTransform::MakeLocal(const WorldTransform& parent, const WorldTransform& world) noexcept
{
    REALITY_ASSERT(parent.m_scale.x != 0.0 && parent.m_scale.y != 0.0 && parent.m_scale.z != 0.0);

    const glm::dquat inverseRotation = glm::conjugate(parent.m_rotation);
    WorldTransform local;
    local.m_position = (inverseRotation * (world.m_position - parent.m_position)) / parent.m_scale;
    local.m_rotation = glm::normalize(inverseRotation * world.m_rotation);
    local.m_scale = world.m_scale / parent.m_scale;
    return local;
}

glm::dvec3 WorldTransform::TransformPoint(const glm::dvec3& point) const noexcept
{
    return m_position + m_rotation * (m_scale * point);
}

WorldAabb WorldTransform::TransformBounds(const Aabb& localBounds) const noexcept
{
    if (localBounds.IsEmpty())
    {
        return WorldAabb();
    }

    const glm::dvec3 min(localBounds.GetMin());
    const glm::dvec3 max(localBounds.GetMax());
    const glm::dvec3 center = TransformPoint((min + max) * 0.5);
    const glm::dvec3 localExtents = (max - min) * 0.5;

    // Arvo, "Transforming Axis-Aligned Bounding Boxes", Graphics Gems, 1990.
    const glm::dmat3 rotation = glm::mat3_cast(m_rotation);
    const glm::dvec3 extents = glm::abs(rotation[0] * m_scale.x) * localExtents.x
        + glm::abs(rotation[1] * m_scale.y) * localExtents.y
        + glm::abs(rotation[2] * m_scale.z) * localExtents.z;

    return WorldAabb(center - extents, center + extents);
}

} // namespace reality::core
