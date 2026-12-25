#pragma once

#include <RealityEditor/Viewport/CameraGesture.h>
#include <RealityEditor/Viewport/CameraInput.h>
#include <RealityEditor/Viewport/ViewportControls.h>

namespace reality::core
{
class InputSystem;
}

namespace reality::editor
{

// Decides which input is for the scene, and turns it into gestures of the camera.
//
// The viewport is a window of Dear ImGui, so ImGuiSession gives Dear ImGui the mouse and the keyboard over it, and the
// InputSystem sees nothing. So:
// - The buttons, the wheel and Alt come from Dear ImGui, in every gesture. It always receives the releases.
// - Orbit, Pan and Dolly use the movement of the mouse of Dear ImGui.
// - Fly captures the cursor (InputSystem::SetCursorMode): from there on, the movement, the keys and the wheel come from
//   the InputSystem, and Dear ImGui receives no presses, so no shortcut nor field does. A key that was already down when
//   it started is only known to Dear ImGui: both are asked.
//
// A gesture starts with a press over the image and nothing else over it, and goes on, although the mouse leaves it, until
// the release of its button or the loss of the focus of the application. The wheel zooms only over the image. While a
// field is being typed in, the press that starts a gesture first takes the keyboard away from it, which ends its edition.
//
// Alt must not move the focus to the menus: the window of the viewport has ImGuiWindowFlags_NoNav, and takes the key with
// ImGui::SetItemKeyOwner or its equivalent.
//
// A tool of the viewport that owns the mouse (IViewportTool) keeps the camera from starting a gesture.
//
// Lifetime: the InputSystem must outlive it; the destructor releases the cursor if it was captured here.
// Threads: the Game Thread, between ImGuiSession::BeginFrame and EndFrame.
class ViewportInput
{
public:
    explicit ViewportInput(core::InputSystem& input, ViewportControls controls = ViewportControls::Scene) noexcept;
    ~ViewportInput();

    ViewportInput(const ViewportInput&) = delete;
    ViewportInput& operator=(const ViewportInput&) = delete;

    // Once per frame. isHovered: the mouse is over the image, and no separator of PanelHost is being dragged.
    // isMouseTaken: a tool wants it, so no gesture starts.
    CameraInput Update(bool isHovered, bool isMouseTaken = false);

    CameraGesture GetGesture() const noexcept { return m_gesture; }

    // Ends the gesture, such as when a dialog appears.
    void Cancel();

private:
    void SetGesture(CameraGesture gesture);

    core::InputSystem& m_input;
    CameraGesture m_gesture = CameraGesture::None;
    ViewportControls m_controls = ViewportControls::Scene;
};

} // namespace reality::editor
