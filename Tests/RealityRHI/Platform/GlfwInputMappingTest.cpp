#include "Platform/Glfw/GlfwInputMapping.h"

#include <GLFW/glfw3.h>

#include <doctest/doctest.h>

#include <bitset>

using namespace reality::core;
using reality::rhi::GlfwInputMapping;

TEST_CASE("Every GLFW key maps to a different key of the engine, and all of them are covered")
{
    std::bitset<kKeyCount> mapped;
    for (int glfwKey = GLFW_KEY_UNKNOWN; glfwKey <= GLFW_KEY_LAST + 10; ++glfwKey)
    {
        const Key key = GlfwInputMapping::ToKey(glfwKey);
        REQUIRE(static_cast<std::size_t>(key) < kKeyCount);
        if (key != Key::Unknown)
        {
            CHECK_FALSE(mapped.test(static_cast<std::size_t>(key)));
            mapped.set(static_cast<std::size_t>(key));
        }
    }
    CHECK(mapped.count() == kKeyCount - 1);

    CHECK(GlfwInputMapping::ToKey(GLFW_KEY_W) == Key::W);
    CHECK(GlfwInputMapping::ToKey(GLFW_KEY_0) == Key::Digit0);
    CHECK(GlfwInputMapping::ToKey(GLFW_KEY_F12) == Key::F12);
    CHECK(GlfwInputMapping::ToKey(GLFW_KEY_KP_5) == Key::Keypad5);
    CHECK(GlfwInputMapping::ToKey(GLFW_KEY_MENU) == Key::Menu);
}

TEST_CASE("GLFW mouse buttons map in order, and others to nothing")
{
    CHECK(GlfwInputMapping::ToMouseButton(GLFW_MOUSE_BUTTON_LEFT) == MouseButton::Left);
    CHECK(GlfwInputMapping::ToMouseButton(GLFW_MOUSE_BUTTON_LAST) == MouseButton::Extra5);
    CHECK_FALSE(GlfwInputMapping::ToMouseButton(-1).has_value());
    CHECK_FALSE(GlfwInputMapping::ToMouseButton(GLFW_MOUSE_BUTTON_LAST + 1).has_value());
}

TEST_CASE("Gamepad sticks point up and triggers go from 0 to 1")
{
    GLFWgamepadstate state{};
    state.buttons[GLFW_GAMEPAD_BUTTON_A] = GLFW_PRESS;
    state.buttons[GLFW_GAMEPAD_BUTTON_DPAD_LEFT] = GLFW_PRESS;
    state.axes[GLFW_GAMEPAD_AXIS_LEFT_X] = 0.5f;
    state.axes[GLFW_GAMEPAD_AXIS_LEFT_Y] = -1.0f;
    state.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y] = 0.25f;
    state.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER] = -1.0f;
    state.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER] = 1.0f;

    const GamepadState result = GlfwInputMapping::ToGamepadState(state);
    CHECK(result.buttons.count() == 2);
    CHECK(result.buttons.test(static_cast<std::size_t>(GamepadButton::South)));
    CHECK(result.buttons.test(static_cast<std::size_t>(GamepadButton::DpadLeft)));
    CHECK(result.axes[static_cast<std::size_t>(GamepadAxis::LeftX)] == 0.5f);
    CHECK(result.axes[static_cast<std::size_t>(GamepadAxis::LeftY)] == 1.0f);
    CHECK(result.axes[static_cast<std::size_t>(GamepadAxis::RightY)] == -0.25f);
    CHECK(result.axes[static_cast<std::size_t>(GamepadAxis::LeftTrigger)] == 0.0f);
    CHECK(result.axes[static_cast<std::size_t>(GamepadAxis::RightTrigger)] == 1.0f);
}

TEST_CASE("A trigger missing from the gamepad mapping reads released")
{
    // GLFW leaves unmapped axes at 0.
    const GamepadState result = GlfwInputMapping::ToGamepadState(GLFWgamepadstate{});
    CHECK(result.axes[static_cast<std::size_t>(GamepadAxis::LeftTrigger)] == 0.0f);
    CHECK(result.axes[static_cast<std::size_t>(GamepadAxis::RightTrigger)] == 0.0f);
}
