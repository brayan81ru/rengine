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
constexpr double kNoWeight = 1e-12; // Squared component of an axis that is only the rounding of a turn.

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

glm::dvec3 GizmoMath::GetLocalScale(const glm::dquat& rotation, const glm::dvec3& factor) noexcept
{
    glm::dvec3 result(1.0);
    for (int i = 0; i < 3; ++i)
    {
        glm::dvec3 axis(0.0);
        axis[i] = 1.0;
        axis = rotation * axis;
        double change = 0.0;
        double total = 0.0;
        for (int k = 0; k < 3; ++k)
        {
            const double weight = axis[k] * axis[k];
            if (weight > kNoWeight)
            {
                change += weight * (factor[k] - 1.0);
                total += weight;
            }
        }
        // Over the total, so that one axis alone gives exactly its factor.
        result[i] = total > 0.0 ? 1.0 + change / total : 1.0;
    }
    return result;
}

std::optional<core::WorldTransform> GizmoMath::Apply(const core::WorldTransform& start,
                                                     const core::WorldTransform& parent, const glm::dvec3& pivot,
                                                     const GizmoDelta& delta, double scaleSnap) noexcept
{
    core::WorldTransform result = start;
    const core::WorldTransform world = core::WorldTransform::Compose(parent, start);
    const glm::dvec3 factor = delta.m_isWorldScale ? GetLocalScale(world.m_rotation, delta.m_scale) : delta.m_scale;

    for (int i = 0; i < 3; ++i)
    {
        if (factor[i] == 1.0 || start.m_scale[i] == 0.0)
        {
            continue;
        }
        const double value = Snap(start.m_scale[i] * factor[i], scaleSnap);
        result.m_scale[i] = std::copysign(std::max(std::abs(value), kMinimumScale), start.m_scale[i]);
    }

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
    if (offset != glm::dvec3(0.0) && (isRotated || delta.m_scale != glm::dvec3(1.0)))
    {
        // As the previous editor (TransformGizmoApply.cpp, OffsetForScale), the same for all the entities.
        glm::dvec3 grown = offset;
        for (std::size_t i = 0; i < 3; ++i)
        {
            const int k = static_cast<int>(i);
            if (delta.m_scale[k] == 1.0)
            {
                continue;
            }
            const double spread = std::max(Snap(delta.m_scale[k], scaleSnap), kMinimumScale);
            grown += delta.m_scaleAxes[i] * (glm::dot(delta.m_scaleAxes[i], offset) * (spread - 1.0));
        }
        offset = grown;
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
