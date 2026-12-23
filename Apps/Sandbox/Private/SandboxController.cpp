#include "SandboxController.h"

#include "SandboxLayout.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Input/InputSystem.h>

#include <algorithm>
#include <cmath>

namespace reality::sandbox
{

namespace
{

core::CVar<float> CVarHue("sys.Sandbox.Background.Hue", 220.0f, "Initial hue of the background, degrees.");
core::CVar<float> CVarSaturation("sys.Sandbox.Background.Saturation", 0.6f,
                                 "Saturation of the background, [0, 1].");
core::CVar<float> CVarBrightness("sys.Sandbox.Background.Brightness", 0.35f,
                                 "Initial brightness of the background, [0, 1].");
core::CVar<float> CVarScale("sys.Sandbox.Image.Scale", 1.0f, "Initial scale of the large image.");
core::CVar<std::int32_t> CVarSelected("sys.Sandbox.SelectedTexture", 0, "Initially selected texture.");
core::CVar<float> CVarMinScale("sys.Sandbox.Image.MinScale", 0.2f, "Smallest scale of the large image.");
core::CVar<float> CVarMaxScale("sys.Sandbox.Image.MaxScale", 3.0f, "Largest scale of the large image.");
core::CVar<float> CVarHueSpeed("sys.Sandbox.Input.HueSpeed", 90.0f, "Degrees of hue per second.");
core::CVar<float> CVarBrightnessSpeed("sys.Sandbox.Input.BrightnessSpeed", 0.5f, "Brightness per second.");
core::CVar<float> CVarMoveSpeed("sys.Sandbox.Input.MoveSpeed", 0.5f,
                                "Movement of the image per second, in windows.");
core::CVar<float> CVarScaleSpeed("sys.Sandbox.Input.ScaleSpeed", 1.0f, "Scale per second.");
core::CVar<float> CVarWheelStep("sys.Sandbox.Input.WheelStep", 0.1f, "Scale of one step of the wheel.");
core::CVar<float> CVarMouseHueRange("sys.Sandbox.Input.MouseHueRange", 360.0f,
                                    "Degrees of hue of a drag across the window.");

// -1, 0 or 1.
float Direction(const core::InputSystem& input, core::Key negative, core::Key positive) noexcept
{
    return (input.IsKeyDown(positive) ? 1.0f : 0.0f) - (input.IsKeyDown(negative) ? 1.0f : 0.0f);
}

} // namespace

SandboxController::SandboxController(std::uint32_t textureCount, SandboxView view)
    : m_textureCount(std::max(textureCount, 1u))
{
    Reset();
    m_state.view = view;
}

void SandboxController::Reset()
{
    const SandboxView view = m_state.view;
    m_state = {};
    m_state.view = view;
    m_state.hue = CVarHue.Get();
    m_state.saturation = CVarSaturation.Get();
    m_state.brightness = CVarBrightness.Get();
    m_state.imageScale = CVarScale.Get();
    m_state.selected = static_cast<std::uint32_t>(
        std::clamp<std::int64_t>(CVarSelected.Get(), 0, std::int64_t{m_textureCount} - 1));
    Constrain();
}

SandboxCommands SandboxController::Update(const core::InputSystem& input, rhi::Extent2D windowSize,
                                          float seconds)
{
    SandboxCommands commands;
    ReadKeyboard(input, seconds, commands);
    if (m_state.view == SandboxView::Overlay2D)
    {
        ReadMouse(input, windowSize);
    }
    ReadGamepads(input, seconds, commands);
    Constrain();
    return commands;
}

void SandboxController::ReadKeyboard(const core::InputSystem& input, float seconds, SandboxCommands& commands)
{
    using core::Key;
    const bool isAltDown = input.IsKeyDown(Key::LeftAlt) || input.IsKeyDown(Key::RightAlt);
    commands.quit |= input.WasKeyPressed(Key::Escape);
    commands.toggleFullscreen |=
        input.WasKeyPressed(Key::F11) || (isAltDown && input.WasKeyPressed(Key::Enter));
    commands.cycleVSync |= input.WasKeyPressed(Key::V);
    commands.printControls |= input.WasKeyPressed(Key::F1);
    commands.toggleStats |= input.WasKeyPressed(Key::F3);
    if (input.WasKeyPressed(Key::Tab))
    {
        ToggleView();
    }
    if (m_state.view == SandboxView::Scene)
    {
        commands.resetCamera |= input.WasKeyPressed(Key::R);
        commands.cycleDebugView |= input.WasKeyPressed(Key::F2);
        commands.selectNext |= input.WasKeyPressed(Key::O);
        commands.toggleNight |= input.WasKeyPressed(Key::N);
        return;
    }

    m_state.hue += Direction(input, Key::Left, Key::Right) * CVarHueSpeed.Get() * seconds;
    m_state.brightness += Direction(input, Key::Down, Key::Up) * CVarBrightnessSpeed.Get() * seconds;
    m_state.imageOffset += glm::vec2(Direction(input, Key::A, Key::D), Direction(input, Key::W, Key::S)) *
                           (CVarMoveSpeed.Get() * seconds);
    m_state.imageScale += Direction(input, Key::Z, Key::X) * CVarScaleSpeed.Get() * seconds;
    if (input.WasKeyPressed(Key::Q))
    {
        Select(-1);
    }
    if (input.WasKeyPressed(Key::E))
    {
        Select(1);
    }
    if (input.WasKeyPressed(Key::R))
    {
        Reset();
    }
}

void SandboxController::ReadMouse(const core::InputSystem& input, rhi::Extent2D windowSize)
{
    using core::MouseButton;
    if (input.WasMouseButtonPressed(MouseButton::Left))
    {
        const SandboxLayout layout(windowSize, m_textureCount, m_state);
        if (const auto thumbnail = layout.FindThumbnail(input.GetMousePosition()))
        {
            m_state.selected = *thumbnail;
        }
        else
        {
            m_drag = Drag::Image;
        }
    }
    if (input.WasMouseButtonPressed(MouseButton::Right))
    {
        m_drag = Drag::Color;
    }

    if (!windowSize.IsEmpty())
    {
        const glm::vec2 delta =
            input.GetMouseDelta() / glm::vec2(static_cast<float>(windowSize.width),
                                              static_cast<float>(windowSize.height));
        // The frame of the press includes movement from before it.
        if (m_drag == Drag::Image && !input.WasMouseButtonPressed(MouseButton::Left))
        {
            m_state.imageOffset += delta;
        }
        else if (m_drag == Drag::Color && !input.WasMouseButtonPressed(MouseButton::Right))
        {
            m_state.hue += delta.x * CVarMouseHueRange.Get();
            m_state.brightness -= delta.y;
        }
    }

    const bool isHeld = (m_drag == Drag::Image && input.IsMouseButtonDown(MouseButton::Left)) ||
                        (m_drag == Drag::Color && input.IsMouseButtonDown(MouseButton::Right));
    if (!isHeld)
    {
        m_drag = Drag::None;
    }
    m_state.imageScale += input.GetScrollDelta().y * CVarWheelStep.Get();
}

void SandboxController::ReadGamepads(const core::InputSystem& input, float seconds, SandboxCommands& commands)
{
    using core::GamepadAxis;
    using core::GamepadButton;
    for (std::size_t slot = 0; slot < core::InputSystem::kMaxGamepads; ++slot)
    {
        // Every query of an empty slot reads as released or zero.
        const auto axis = [&](GamepadAxis which) { return input.GetGamepadAxis(slot, which); };
        const auto pressed = [&](GamepadButton which) { return input.WasGamepadButtonPressed(slot, which); };

        commands.quit |= pressed(GamepadButton::Start);
        commands.toggleFullscreen |= pressed(GamepadButton::North);
        commands.cycleVSync |= pressed(GamepadButton::West);
        commands.printControls |= pressed(GamepadButton::Back);
        if (pressed(GamepadButton::RightStick))
        {
            ToggleView();
        }
        if (m_state.view == SandboxView::Scene)
        {
            commands.resetCamera |= pressed(GamepadButton::South);
            commands.cycleDebugView |= pressed(GamepadButton::East);
            commands.selectNext |= pressed(GamepadButton::DpadRight);
            commands.toggleNight |= pressed(GamepadButton::DpadUp);
            continue;
        }

        m_state.hue += axis(GamepadAxis::LeftX) * CVarHueSpeed.Get() * seconds;
        m_state.brightness += axis(GamepadAxis::LeftY) * CVarBrightnessSpeed.Get() * seconds;
        // Sticks have +Y up, the offset +Y down.
        m_state.imageOffset += glm::vec2(axis(GamepadAxis::RightX), -axis(GamepadAxis::RightY)) *
                               (CVarMoveSpeed.Get() * seconds);
        m_state.imageScale += (axis(GamepadAxis::RightTrigger) - axis(GamepadAxis::LeftTrigger)) *
                              CVarScaleSpeed.Get() * seconds;
        if (pressed(GamepadButton::LeftBumper) || pressed(GamepadButton::DpadLeft))
        {
            Select(-1);
        }
        if (pressed(GamepadButton::RightBumper) || pressed(GamepadButton::DpadRight))
        {
            Select(1);
        }
        if (pressed(GamepadButton::South))
        {
            Reset();
        }
    }
}

void SandboxController::ToggleView() noexcept
{
    m_state.view = m_state.view == SandboxView::Scene ? SandboxView::Overlay2D : SandboxView::Scene;
    m_drag = Drag::None;
}

void SandboxController::Select(int step)
{
    const std::int64_t count = m_textureCount;
    m_state.selected = static_cast<std::uint32_t>((std::int64_t{m_state.selected} + step + count) % count);
}

void SandboxController::Constrain()
{
    m_state.hue = std::fmod(m_state.hue, 360.0f);
    if (m_state.hue < 0.0f)
    {
        m_state.hue += 360.0f;
    }
    m_state.saturation = std::clamp(m_state.saturation, 0.0f, 1.0f);
    m_state.brightness = std::clamp(m_state.brightness, 0.0f, 1.0f);
    // The center of the image stays inside the window.
    m_state.imageOffset = glm::clamp(m_state.imageOffset, glm::vec2(-0.5f), glm::vec2(0.5f));
    const float minScale = std::max(CVarMinScale.Get(), 0.0f);
    m_state.imageScale = std::clamp(m_state.imageScale, minScale, std::max(CVarMaxScale.Get(), minScale));
}

} // namespace reality::sandbox
