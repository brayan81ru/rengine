#include <RealityEditor/Viewport/ViewportInput.h>

#include <RealityCore/Input/InputSystem.h>

#include <imgui.h>

namespace reality::editor
{
namespace
{

ImGuiMouseButton GetButton(CameraGesture gesture) noexcept
{
    switch (gesture)
    {
    case CameraGesture::Orbit: return ImGuiMouseButton_Left;
    case CameraGesture::Pan: return ImGuiMouseButton_Middle;
    case CameraGesture::Fly:
    case CameraGesture::Dolly:
    case CameraGesture::None: break;
    }
    return ImGuiMouseButton_Right;
}

CameraGesture GetPressedGesture(ViewportControls controls)
{
    if (controls == ViewportControls::Asset)
    {
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            return CameraGesture::Orbit;
        }
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
        {
            return CameraGesture::Dolly;
        }
        return ImGui::IsMouseClicked(ImGuiMouseButton_Middle) ? CameraGesture::Pan : CameraGesture::None;
    }
    const bool isAlt = ImGui::GetIO().KeyAlt;
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
    {
        return isAlt ? CameraGesture::Dolly : CameraGesture::Fly;
    }
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && isAlt)
    {
        return CameraGesture::Orbit;
    }
    return ImGui::IsMouseClicked(ImGuiMouseButton_Middle) ? CameraGesture::Pan : CameraGesture::None;
}

} // namespace

ViewportInput::ViewportInput(core::InputSystem& input, ViewportControls controls) noexcept
    : m_input(input)
    , m_controls(controls)
{
}

ViewportInput::~ViewportInput()
{
    Cancel();
}

void ViewportInput::Cancel()
{
    SetGesture(CameraGesture::None);
}

void ViewportInput::SetGesture(CameraGesture gesture)
{
    if (gesture == m_gesture)
    {
        return;
    }
    if (gesture == CameraGesture::Fly)
    {
        m_input.SetCursorMode(core::CursorMode::Captured);
    }
    else if (m_gesture == CameraGesture::Fly)
    {
        m_input.SetCursorMode(core::CursorMode::Normal);
    }
    m_gesture = gesture;
}

CameraInput ViewportInput::Update(bool isHovered, bool isMouseTaken)
{
    const ImGuiIO& io = ImGui::GetIO();
    if (m_gesture != CameraGesture::None && !ImGui::IsMouseDown(GetButton(m_gesture)))
    {
        SetGesture(CameraGesture::None);
    }
    bool hasStarted = false;
    if (m_gesture == CameraGesture::None && isHovered && !isMouseTaken)
    {
        SetGesture(GetPressedGesture(m_controls));
        hasStarted = m_gesture != CameraGesture::None;
    }

    CameraInput result;
    result.gesture = m_gesture;
    if (m_gesture == CameraGesture::Fly)
    {
        const auto isDown = [this](core::Key key, ImGuiKey other) {
            return m_input.IsKeyDown(key) || ImGui::IsKeyDown(other);
        };
        const auto axis = [&isDown](core::Key negative, ImGuiKey otherNegative, core::Key positive,
                                    ImGuiKey otherPositive) {
            return (isDown(positive, otherPositive) ? 1.0 : 0.0) - (isDown(negative, otherNegative) ? 1.0 : 0.0);
        };
        result.move = {axis(core::Key::A, ImGuiKey_A, core::Key::D, ImGuiKey_D),
                       axis(core::Key::Q, ImGuiKey_Q, core::Key::E, ImGuiKey_E),
                       axis(core::Key::S, ImGuiKey_S, core::Key::W, ImGuiKey_W)};
        result.isFast = isDown(core::Key::LeftShift, ImGuiKey_LeftShift);
        // The cursor is captured from the next events on: the movement of this frame is not of the gesture.
        if (!hasStarted)
        {
            result.mouseDelta = glm::dvec2(m_input.GetMouseDelta());
        }
        result.wheel = static_cast<double>(m_input.GetScrollDelta().y);
    }
    else
    {
        if (m_gesture != CameraGesture::None && !hasStarted)
        {
            result.mouseDelta = {io.MouseDelta.x, io.MouseDelta.y};
        }
        result.wheel = isHovered ? static_cast<double>(io.MouseWheel) : 0.0;
    }
    return result;
}

} // namespace reality::editor
