#include <RealityEditor/Gizmos/GizmoMath.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>

namespace reality::editor
{
namespace
{

constexpr double kParallel = 1e-6;
constexpr double kMinimumScale = 0.01;

} // namespace

std::optional<double> GizmoMath::ProjectOnAxis(const ViewportRay& ray, const glm::dvec3& origin,
                                               const glm::dvec3& axis) noexcept
{
    const glm::dvec3 offset = origin - ray.m_origin;
    const double along = glm::dot(axis, ray.m_direction);
    const double denominator = 1.0 - along * along;
    if (denominator < kParallel)
    {
        return std::nullopt;
    }
    const double onRay = glm::dot(ray.m_direction, offset);
    const double onAxis = glm::dot(axis, offset);
    if ((onRay - along * onAxis) / denominator <= 0.0)
    {
        return std::nullopt;
    }
    return (along * onRay - onAxis) / denominator;
}

std::optional<glm::dvec3> GizmoMath::HitPlane(const ViewportRay& ray, const glm::dvec3& origin,
                                              const glm::dvec3& normal) noexcept
{
    const double denominator = glm::dot(normal, ray.m_direction);
    if (std::abs(denominator) < kParallel)
    {
        return std::nullopt;
    }
    const double distance = glm::dot(normal, origin - ray.m_origin) / denominator;
    if (distance <= 0.0)
    {
        return std::nullopt;
    }
    return ray.m_origin + ray.m_direction * distance;
}

double GizmoMath::GetAngle(const glm::dvec3& a, const glm::dvec3& b, const glm::dvec3& axis) noexcept
{
    const double angle = glm::degrees(std::atan2(glm::dot(axis, glm::cross(a, b)), glm::dot(a, b)));
    return angle <= -180.0 ? 180.0 : angle;
}

double GizmoMath::Snap(double value, double step) noexcept
{
    return step > 0.0 ? std::round(value / step) * step : value;
}

std::optional<core::WorldTransform> GizmoMath::Apply(const core::WorldTransform& start,
                                                     const core::WorldTransform& parent, const glm::dvec3& pivot,
                                                     const GizmoDelta& delta, double scaleSnap) noexcept
{
    core::WorldTransform result = start;

    glm::dvec3 ratio(1.0); // The one that is applied, after the snapping.
    for (int i = 0; i < 3; ++i)
    {
        if (delta.m_scale[i] == 1.0 || start.m_scale[i] == 0.0)
        {
            continue;
        }
        const double value = Snap(start.m_scale[i] * delta.m_scale[i], scaleSnap);
        result.m_scale[i] = std::copysign(std::max(std::abs(value), kMinimumScale), start.m_scale[i]);
        ratio[i] = result.m_scale[i] / start.m_scale[i];
    }

    const core::WorldTransform world = core::WorldTransform::Compose(parent, start);
    const bool isRotated = delta.m_angle != 0.0;
    const glm::dquat turn = isRotated ? glm::angleAxis(glm::radians(delta.m_angle), delta.m_axis)
                                      : glm::dquat::wxyz(1.0, 0.0, 0.0, 0.0);
    if (isRotated)
    {
        result.m_rotation = glm::normalize(glm::conjugate(parent.m_rotation) * turn * parent.m_rotation
                                           * start.m_rotation);
    }

    glm::dvec3 offset = world.m_position - pivot;
    bool isMoved = delta.m_translation != glm::dvec3(0.0);
    if (offset != glm::dvec3(0.0) && (isRotated || ratio != glm::dvec3(1.0)))
    {
        if (ratio != glm::dvec3(1.0))
        {
            offset = world.m_rotation * (ratio * (glm::conjugate(world.m_rotation) * offset));
        }
        offset = turn * offset;
        isMoved = true;
    }
    if (isMoved)
    {
        if (parent.m_scale.x == 0.0 || parent.m_scale.y == 0.0 || parent.m_scale.z == 0.0)
        {
            return std::nullopt;
        }
        core::WorldTransform moved = world;
        moved.m_position = pivot + offset + delta.m_translation;
        result.m_position = core::WorldTransform::MakeLocal(parent, moved).m_position;
    }
    return result;
}

} // namespace reality::editor
