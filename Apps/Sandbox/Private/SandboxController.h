#pragma once

#include "SandboxCommands.h"
#include "SandboxState.h"

#include <RealityRHI/Platform/Extent2D.h>

#include <cstdint>

namespace reality::core
{
class InputSystem;
}

namespace reality::sandbox
{

// Turns keyboard, mouse and gamepads into changes of SandboxState and commands. The bindings are those of
// ControlsHelp; every connected gamepad works. In the 3D scene the camera belongs to engine::FreeCameraSystem, so
// only the common controls and those of the scene are read here.
//
// CVars. The initial state, restored by the reset control:
// - sys.Sandbox.Background.Hue, .Saturation, .Brightness
// - sys.Sandbox.Image.Scale
// - sys.Sandbox.SelectedTexture
// Read by every Update:
// - sys.Sandbox.Input.HueSpeed (degrees/s), .BrightnessSpeed, .MoveSpeed (windows/s), .ScaleSpeed
// - sys.Sandbox.Input.WheelStep: change of scale of one step of the wheel.
// - sys.Sandbox.Input.MouseHueRange: degrees of hue of a drag across the whole window.
// - sys.Sandbox.Image.MinScale, .MaxScale
class SandboxController
{
public:
    // view: the one at the start. Only the controls of toggling change it.
    explicit SandboxController(std::uint32_t textureCount, SandboxView view = SandboxView::Scene);

    const SandboxState& GetState() const noexcept { return m_state; }

    // Once per frame, after InputSystem::Update. windowSize in screen coordinates.
    SandboxCommands Update(const core::InputSystem& input, rhi::Extent2D windowSize, float seconds);

private:
    enum class Drag : std::uint8_t
    {
        None,
        Image,
        Color
    };

    void Reset();
    void ReadKeyboard(const core::InputSystem& input, float seconds, SandboxCommands& commands);
    void ReadMouse(const core::InputSystem& input, rhi::Extent2D windowSize);
    void ReadGamepads(const core::InputSystem& input, float seconds, SandboxCommands& commands);
    void Select(int step);
    void ToggleView() noexcept;
    // Keeps every value in its range.
    void Constrain();

    std::uint32_t m_textureCount;
    SandboxState m_state;
    Drag m_drag = Drag::None;
};

} // namespace reality::sandbox
