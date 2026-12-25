#include <RealityEditor/Viewport/ViewportProjection.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityEditor/Viewport/EditorCamera.h>
#include <RealityEngine/Camera/CameraOptics.h>

#include <algorithm>
#include <cmath>

namespace reality::editor
{

ViewportProjection::ViewportProjection(const EditorCamera& camera, const ImVec2& position, const ImVec2& size) noexcept
    : m_position(camera.GetPosition())
    , m_right(camera.GetRight())
    , m_up(camera.GetUp())
    , m_forward(camera.GetForward())
    , m_tanHalfFov(std::tan(static_cast<double>(engine::CameraOptics::GetVerticalFov(camera.GetOptics())) * 0.5))
    , m_nearPlane(static_cast<double>(engine::CameraOptics::GetNearPlane(camera.GetOptics())))
    , m_screenPosition(position)
    , m_screenSize(size)
{
    REALITY_ASSERT(size.x > 0.0f && size.y > 0.0f);
}

std::optional<ImVec2> ViewportProjection::ToScreen(const glm::dvec3& world) const noexcept
{
    const glm::dvec3 offset = world - m_position;
    const double depth = glm::dot(offset, m_forward);
    if (depth < m_nearPlane)
    {
        return std::nullopt;
    }
    const double aspect = static_cast<double>(m_screenSize.x) / static_cast<double>(m_screenSize.y);
    const double x = glm::dot(offset, m_right) / (depth * m_tanHalfFov * aspect);
    const double y = glm::dot(offset, m_up) / (depth * m_tanHalfFov);
    return ImVec2(m_screenPosition.x + static_cast<float>((x * 0.5 + 0.5)) * m_screenSize.x,
                  m_screenPosition.y + static_cast<float>((0.5 - y * 0.5)) * m_screenSize.y);
}

ViewportRay ViewportProjection::GetRay(const ImVec2& screen) const noexcept
{
    const double aspect = static_cast<double>(m_screenSize.x) / static_cast<double>(m_screenSize.y);
    const double x = static_cast<double>((screen.x - m_screenPosition.x) / m_screenSize.x) * 2.0 - 1.0;
    const double y = 1.0 - static_cast<double>((screen.y - m_screenPosition.y) / m_screenSize.y) * 2.0;
    return {m_position, glm::normalize(m_forward + m_right * (x * m_tanHalfFov * aspect) + m_up * (y * m_tanHalfFov))};
}

double ViewportProjection::GetUnitSize(const glm::dvec3& world) const noexcept
{
    const double depth = std::max(glm::dot(world - m_position, m_forward), m_nearPlane);
    return depth * m_tanHalfFov * 2.0 / static_cast<double>(m_screenSize.y);
}

} // namespace reality::editor
