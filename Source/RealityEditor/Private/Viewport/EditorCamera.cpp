#include <RealityEditor/Viewport/EditorCamera.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityEngine/Camera/CameraOptics.h>
#include <RealityRenderer/Scene/CameraProxy.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>

namespace reality::editor
{

void EditorCamera::SetPose(const glm::dvec3& position, double yaw, double pitch) noexcept
{
    m_position = position;
    m_yaw = std::remainder(yaw, 360.0);
    m_pitch = std::clamp(pitch, -kMaxPitch, kMaxPitch);
}

void EditorCamera::Focus(const glm::dvec3& pivot, double distance) noexcept
{
    m_distance = std::clamp(distance, kMinDistance, kMaxDistance);
    m_position = pivot - GetForward() * m_distance;
}

void EditorCamera::Look(double yaw, double pitch) noexcept
{
    SetPose(m_position, m_yaw + yaw, m_pitch + pitch);
}

void EditorCamera::Orbit(double yaw, double pitch) noexcept
{
    const glm::dvec3 pivot = GetPivot();
    Look(yaw, pitch);
    m_position = pivot - GetForward() * m_distance;
}

void EditorCamera::Move(const glm::dvec3& offset) noexcept
{
    m_position += offset;
}

void EditorCamera::Pan(const glm::dvec2& delta, double viewportHeight) noexcept
{
    if (viewportHeight <= 0.0)
    {
        return;
    }
    // Meters per unit of the mouse at the distance of the pivot.
    const double fov = static_cast<double>(engine::CameraOptics::GetVerticalFov(m_optics));
    const double unit = 2.0 * m_distance * std::tan(fov * 0.5) / viewportHeight;
    Move((GetRight() * -delta.x + GetUp() * delta.y) * unit);
}

void EditorCamera::Zoom(double factor) noexcept
{
    REALITY_ASSERT(factor > 0.0);
    Focus(GetPivot(), m_distance * factor);
}

glm::dvec3 EditorCamera::GetPivot() const noexcept
{
    return m_position + GetForward() * m_distance;
}

glm::dquat EditorCamera::GetRotation() const noexcept
{
    // A positive yaw turns to the right, which is a negative angle around +Y.
    return glm::angleAxis(glm::radians(-m_yaw), glm::dvec3(0.0, 1.0, 0.0))
        * glm::angleAxis(glm::radians(m_pitch), glm::dvec3(1.0, 0.0, 0.0));
}

glm::dvec3 EditorCamera::GetForward() const noexcept
{
    return GetRotation() * glm::dvec3(0.0, 0.0, -1.0);
}

glm::dvec3 EditorCamera::GetRight() const noexcept
{
    return GetRotation() * glm::dvec3(1.0, 0.0, 0.0);
}

glm::dvec3 EditorCamera::GetUp() const noexcept
{
    return GetRotation() * glm::dvec3(0.0, 1.0, 0.0);
}

renderer::CameraProxy EditorCamera::MakeProxy(rhi::Extent2D extent) const noexcept
{
    REALITY_ASSERT(!extent.IsEmpty());
    renderer::CameraProxy result;
    result.position = m_position;
    result.rotation = GetRotation();
    result.projection = engine::CameraOptics::MakeProjection(
        m_optics, static_cast<float>(extent.width) / static_cast<float>(extent.height));
    result.nearPlane = engine::CameraOptics::GetNearPlane(m_optics);
    result.ev100 = engine::CameraOptics::GetEv100(m_optics);
    result.extent = extent;
    return result;
}

} // namespace reality::editor
