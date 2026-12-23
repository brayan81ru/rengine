#include "FakeInputSource.h"
#include "SandboxController.h"
#include "SandboxLayout.h"

#include <RealityCore/Input/InputSystem.h>

#include <doctest/doctest.h>

#include <cstdint>

using namespace reality;
using namespace reality::sandbox;
using core::GamepadAxis;
using core::GamepadButton;
using core::InputEvent;
using core::InputEventType;
using core::Key;
using core::MouseButton;

namespace
{

constexpr rhi::Extent2D kWindow{1000, 800};
constexpr std::uint32_t kTextures = 4;

struct Fixture
{
    FakeInputSource source;
    core::InputSystem input{source};
    SandboxController controller;

    explicit Fixture(SandboxView view = SandboxView::Overlay2D)
        : controller(kTextures, view)
    {
        source.Push(Event(InputEventType::FocusGained));
        Frame();
    }

    static InputEvent Event(InputEventType type)
    {
        InputEvent event;
        event.type = type;
        return event;
    }

    SandboxCommands Frame(float seconds = 0.1f)
    {
        input.Update();
        return controller.Update(input, kWindow, seconds);
    }

    void KeyDown(Key key)
    {
        InputEvent event = Event(InputEventType::KeyPressed);
        event.key = key;
        source.Push(event);
    }

    void KeyUp(Key key)
    {
        InputEvent event = Event(InputEventType::KeyReleased);
        event.key = key;
        source.Push(event);
    }

    void Mouse(InputEventType type, MouseButton button)
    {
        InputEvent event = Event(type);
        event.mouseButton = button;
        source.Push(event);
    }

    void Move(InputEventType type, glm::dvec2 position)
    {
        InputEvent event = Event(type);
        event.vector = position;
        source.Push(event);
    }
};

} // namespace

TEST_CASE("Sandbox: the keyboard changes the color, the image and the selection")
{
    Fixture fixture;
    const SandboxState start = fixture.controller.GetState();
    fixture.KeyDown(Key::Right);
    fixture.KeyDown(Key::Up);
    fixture.KeyDown(Key::D);
    fixture.KeyDown(Key::X);
    fixture.KeyDown(Key::Q);
    fixture.Frame();

    const SandboxState& state = fixture.controller.GetState();
    CHECK(state.hue > start.hue);
    CHECK(state.brightness > start.brightness);
    CHECK(state.imageOffset.x > 0.0f);
    CHECK(state.imageScale > start.imageScale);
    CHECK(state.selected == kTextures - 1); // Wraps around.

    for (const Key key : {Key::Right, Key::Up, Key::D, Key::X, Key::Q})
    {
        fixture.KeyUp(key);
    }
    fixture.KeyDown(Key::R);
    fixture.Frame();
    CHECK(fixture.controller.GetState().hue == start.hue);
    CHECK(fixture.controller.GetState().imageOffset.x == 0.0f);
    CHECK(fixture.controller.GetState().selected == start.selected);
}

TEST_CASE("Sandbox: keys ask for commands once")
{
    Fixture fixture;
    fixture.KeyDown(Key::F11);
    fixture.KeyDown(Key::V);
    fixture.KeyDown(Key::Escape);
    const SandboxCommands commands = fixture.Frame();
    CHECK(commands.toggleFullscreen);
    CHECK(commands.cycleVSync);
    CHECK(commands.quit);
    const SandboxCommands next = fixture.Frame();
    CHECK_FALSE(next.toggleFullscreen);
    CHECK_FALSE(next.quit);
}

TEST_CASE("Sandbox: values stay in range")
{
    Fixture fixture;
    fixture.KeyDown(Key::Left);
    fixture.KeyDown(Key::Down);
    fixture.KeyDown(Key::A);
    fixture.KeyDown(Key::Z);
    for (int i = 0; i < 200; ++i)
    {
        fixture.Frame();
        const SandboxState& state = fixture.controller.GetState();
        REQUIRE(state.hue >= 0.0f);
        REQUIRE(state.hue < 360.0f);
    }
    const SandboxState& state = fixture.controller.GetState();
    CHECK(state.brightness == 0.0f);
    CHECK(state.imageOffset.x == -0.5f);
    CHECK(state.imageScale > 0.0f);
}

TEST_CASE("Sandbox: the mouse selects thumbnails, drags and scales")
{
    Fixture fixture;
    const SandboxLayout layout(kWindow, kTextures, fixture.controller.GetState());
    const ScreenRect third = layout.GetThumbnails()[2];
    fixture.Move(InputEventType::MouseWarped, glm::dvec2(third.position + third.size * 0.5f));
    fixture.Mouse(InputEventType::MouseButtonPressed, MouseButton::Left);
    fixture.Frame();
    CHECK(fixture.controller.GetState().selected == 2);
    fixture.Mouse(InputEventType::MouseButtonReleased, MouseButton::Left);
    fixture.Frame();

    fixture.Move(InputEventType::MouseWarped, {500.0, 400.0});
    fixture.Mouse(InputEventType::MouseButtonPressed, MouseButton::Left);
    fixture.Frame();
    fixture.Move(InputEventType::MouseMoved, {600.0, 320.0});
    fixture.Frame();
    CHECK(fixture.controller.GetState().imageOffset.x == doctest::Approx(0.1f));
    CHECK(fixture.controller.GetState().imageOffset.y == doctest::Approx(-0.1f));
    fixture.Mouse(InputEventType::MouseButtonReleased, MouseButton::Left);
    fixture.Frame();

    const SandboxState before = fixture.controller.GetState();
    fixture.Mouse(InputEventType::MouseButtonPressed, MouseButton::Right);
    fixture.Frame();
    fixture.Move(InputEventType::MouseMoved, {700.0, 240.0});
    fixture.Frame();
    CHECK(fixture.controller.GetState().hue > before.hue);
    CHECK(fixture.controller.GetState().brightness > before.brightness);
    CHECK(fixture.controller.GetState().imageOffset.x == before.imageOffset.x);

    fixture.Move(InputEventType::MouseScrolled, {0.0, 2.0});
    fixture.Frame();
    CHECK(fixture.controller.GetState().imageScale > before.imageScale);
}

TEST_CASE("Sandbox: a gamepad does the same")
{
    Fixture fixture;
    fixture.source.Connect(3, "Test pad");
    fixture.Frame();
    const SandboxState start = fixture.controller.GetState();

    core::GamepadState& pad = fixture.source.GetState(3);
    pad.axes[static_cast<std::size_t>(GamepadAxis::LeftX)] = 1.0f;
    pad.axes[static_cast<std::size_t>(GamepadAxis::RightY)] = 1.0f;
    pad.axes[static_cast<std::size_t>(GamepadAxis::RightTrigger)] = 1.0f;
    pad.buttons.set(static_cast<std::size_t>(GamepadButton::RightBumper));
    pad.buttons.set(static_cast<std::size_t>(GamepadButton::West));
    const SandboxCommands commands = fixture.Frame();

    const SandboxState& state = fixture.controller.GetState();
    CHECK(commands.cycleVSync);
    CHECK_FALSE(commands.quit);
    CHECK(state.hue > start.hue);
    CHECK(state.imageOffset.y < 0.0f); // Stick up moves the image up.
    CHECK(state.imageScale > start.imageScale);
    CHECK(state.selected == 1);

    pad.buttons.reset();
    pad.buttons.set(static_cast<std::size_t>(GamepadButton::Start));
    CHECK(fixture.Frame().quit);
}

TEST_CASE("Sandbox: Tab toggles the view, and the 3D scene leaves the camera keys alone")
{
    Fixture fixture(SandboxView::Scene);
    const SandboxState start = fixture.controller.GetState();
    for (const Key key : {Key::D, Key::Q, Key::X, Key::Right, Key::R, Key::F2})
    {
        fixture.KeyDown(key);
    }
    fixture.Mouse(InputEventType::MouseButtonPressed, MouseButton::Right);
    fixture.Frame();
    fixture.Move(InputEventType::MouseMoved, {700.0, 240.0});
    const SandboxState& state = fixture.controller.GetState();
    const SandboxCommands commands = fixture.Frame();
    CHECK_FALSE(commands.resetCamera); // Only in the frame of the press.
    CHECK(state.imageOffset.x == 0.0f);
    CHECK(state.imageScale == start.imageScale);
    CHECK(state.hue == start.hue);
    CHECK(state.selected == start.selected);

    for (const Key key : {Key::D, Key::Q, Key::X, Key::Right, Key::R, Key::F2})
    {
        fixture.KeyUp(key);
    }
    fixture.Frame();
    fixture.KeyDown(Key::R);
    fixture.KeyDown(Key::F2);
    fixture.KeyDown(Key::N);
    const SandboxCommands pressed = fixture.Frame();
    CHECK(pressed.resetCamera);
    CHECK(pressed.cycleDebugView);
    CHECK(pressed.toggleNight);

    fixture.KeyUp(Key::R);
    fixture.KeyDown(Key::Tab);
    fixture.Frame();
    CHECK(state.view == SandboxView::Overlay2D);
    // The reset of the 2D view keeps the view.
    fixture.KeyDown(Key::R);
    CHECK_FALSE(fixture.Frame().resetCamera);
    CHECK(state.view == SandboxView::Overlay2D);
    fixture.KeyUp(Key::Tab);
    fixture.Frame();
    fixture.KeyDown(Key::Tab);
    fixture.Frame();
    CHECK(state.view == SandboxView::Scene);
}

TEST_CASE("Sandbox: a gamepad toggles the view, and in the 3D scene moves nothing of the 2D one")
{
    Fixture fixture(SandboxView::Scene);
    fixture.source.Connect(0, "Test pad");
    fixture.Frame();
    const SandboxState start = fixture.controller.GetState();

    core::GamepadState& pad = fixture.source.GetState(0);
    pad.axes[static_cast<std::size_t>(GamepadAxis::LeftX)] = 1.0f;
    pad.buttons.set(static_cast<std::size_t>(GamepadButton::South));
    CHECK(fixture.Frame().resetCamera);
    CHECK(fixture.controller.GetState().hue == start.hue);

    pad.buttons.reset();
    pad.buttons.set(static_cast<std::size_t>(GamepadButton::RightStick));
    fixture.Frame();
    CHECK(fixture.controller.GetState().view == SandboxView::Overlay2D);
}
