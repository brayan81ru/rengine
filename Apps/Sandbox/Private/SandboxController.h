#pragma once

#include "SandboxCommands.h"

namespace reality::core
{
class InputSystem;
}

namespace reality::sandbox
{

// Turns the keys and the buttons of the gamepads into commands. The bindings are those of ControlsHelp; every
// connected gamepad works. The camera belongs to engine::FreeCameraSystem.
class SandboxController
{
public:
    // Once per frame, after InputSystem::Update.
    static SandboxCommands Read(const core::InputSystem& input);
};

} // namespace reality::sandbox
