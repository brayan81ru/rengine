#pragma once

#include <RealityCore/Input/GamepadState.h>
#include <RealityCore/Input/Key.h>
#include <RealityCore/Input/MouseButton.h>

#include <optional>

struct GLFWgamepadstate;

namespace reality::rhi
{

// Translation from GLFW values to the ones of the engine. Pure functions that do not need GLFW to be
// initialized, so they are tested without devices.
struct GlfwInputMapping
{
    // Key::Unknown for GLFW_KEY_UNKNOWN and any value the engine does not have.
    static core::Key ToKey(int glfwKey) noexcept;

    // Nothing if the engine does not have the button.
    static std::optional<core::MouseButton> ToMouseButton(int glfwButton) noexcept;

    // GLFW reports sticks with +Y down and triggers in [-1, 1]; the engine uses +Y up and [0, 1].
    // A trigger at exactly 0 is taken as missing from the mapping of the pad and reads released.
    static core::GamepadState ToGamepadState(const GLFWgamepadstate& state) noexcept;
};

} // namespace reality::rhi
