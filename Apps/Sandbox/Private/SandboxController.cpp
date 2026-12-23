#include "SandboxController.h"

#include <RealityCore/Input/InputSystem.h>

namespace reality::sandbox
{

SandboxCommands SandboxController::Read(const core::InputSystem& input)
{
    using core::GamepadButton;
    using core::Key;
    SandboxCommands commands;
    const bool isAltDown = input.IsKeyDown(Key::LeftAlt) || input.IsKeyDown(Key::RightAlt);
    commands.quit = input.WasKeyPressed(Key::Escape);
    commands.toggleFullscreen = input.WasKeyPressed(Key::F11) || (isAltDown && input.WasKeyPressed(Key::Enter));
    commands.cycleVSync = input.WasKeyPressed(Key::V);
    commands.printControls = input.WasKeyPressed(Key::F1);
    commands.toggleStats = input.WasKeyPressed(Key::F3);
    commands.resetCamera = input.WasKeyPressed(Key::R);
    commands.cycleDebugView = input.WasKeyPressed(Key::F2);
    commands.cycleShadowFilter = input.WasKeyPressed(Key::F4);
    commands.selectNext = input.WasKeyPressed(Key::O);
    commands.toggleNight = input.WasKeyPressed(Key::N);
    commands.toggleFlashlight = input.WasKeyPressed(Key::F);
    const auto axis = [&](Key negative, Key positive) {
        return (input.IsKeyDown(positive) ? 1.0f : 0.0f) - (input.IsKeyDown(negative) ? 1.0f : 0.0f);
    };
    commands.sunAzimuth = axis(Key::Left, Key::Right);
    commands.sunElevation = axis(Key::Down, Key::Up);

    for (std::size_t slot = 0; slot < core::InputSystem::kMaxGamepads; ++slot)
    {
        // Every query of an empty slot reads as released.
        const auto pressed = [&](GamepadButton which) { return input.WasGamepadButtonPressed(slot, which); };
        commands.quit |= pressed(GamepadButton::Start);
        commands.toggleFullscreen |= pressed(GamepadButton::North);
        commands.cycleVSync |= pressed(GamepadButton::West);
        commands.printControls |= pressed(GamepadButton::Back);
        commands.resetCamera |= pressed(GamepadButton::South);
        commands.cycleDebugView |= pressed(GamepadButton::East);
        commands.selectNext |= pressed(GamepadButton::DpadRight);
        commands.toggleNight |= pressed(GamepadButton::DpadUp);
    }
    return commands;
}

} // namespace reality::sandbox
