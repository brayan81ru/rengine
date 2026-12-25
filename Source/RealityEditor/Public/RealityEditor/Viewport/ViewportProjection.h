#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityEditor/Viewport/ViewportRay.h>

#include <imgui.h>

#include <optional>

namespace reality::editor
{

class EditorCamera;

// Between the world and the image of the viewport, in the coordinates of the screen of Dear ImGui. For picking, icons and
// gizmos. It subtracts the position of the camera in double, so it is also precise 100 km away from the origin.
//
// A value type: of the camera and of the size of one frame.
class ViewportProjection
{
public:
    // With engine::CameraOptics::GetVerticalFov and the aspect of size, as the image. size: not empty (asserted).
    ViewportProjection(const EditorCamera& camera, const ImVec2& position, const ImVec2& size) noexcept;

    // Empty if the point is not in front of the near plane. It may be out of the image.
    std::optional<ImVec2> ToScreen(const glm::dvec3& world) const noexcept;

    ViewportRay GetRay(const ImVec2& screen) const noexcept; // From the camera.

    // Meters that a unit of the screen covers there, to keep the size of a gizmo. At least those of the near plane.
    double GetUnitSize(const glm::dvec3& world) const noexcept;

    const glm::dvec3& GetCameraPosition() const noexcept { return m_position; }
    const glm::dvec3& GetForward() const noexcept { return m_forward; }
    const ImVec2& GetScreenPosition() const noexcept { return m_screenPosition; }
    const ImVec2& GetScreenSize() const noexcept { return m_screenSize; }

private:
    glm::dvec3 m_position;
    glm::dvec3 m_right;
    glm::dvec3 m_up;
    glm::dvec3 m_forward;
    double m_tanHalfFov; // Vertical.
    double m_nearPlane;
    ImVec2 m_screenPosition;
    ImVec2 m_screenSize;
};

} // namespace reality::editor
