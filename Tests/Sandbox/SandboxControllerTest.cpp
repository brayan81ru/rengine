#include "FakeInputSource.h"
#include "SandboxController.h"

#include <RealityCore/Input/InputSystem.h>

#include <doctest/doctest.h>

using namespace reality;
using namespace reality::sandbox;
using core::GamepadButton;
using core::InputEvent;
using core::InputEventType;
using core::Key;

namespace
{

struct Fixture
{
    FakeInputSource source;
    core::InputSystem input{source};

    Fixture()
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

    SandboxCommands Frame()
    {
        input.Update();
        return SandboxController::Read(input);
    }

    void KeyDown(Key key)
    {
        InputEvent event = Event(InputEventType::KeyPressed);
        event.key = key;
        source.Push(event);
    }
};

} // namespace

TEST_CASE("Sandbox: the arrows move the Sun while they are down")
{
    Fixture fixture;
    fixture.KeyDown(Key::Up);
    fixture.KeyDown(Key::Left);
    for (int frame = 0; frame < 3; ++frame)
    {
        const SandboxCommands commands = fixture.Frame();
        CHECK(commands.sunElevation == 1.0f);
        CHECK(commands.sunAzimuth == -1.0f);
    }
    fixture.KeyDown(Key::Right);
    CHECK(fixture.Frame().sunAzimuth == 0.0f);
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

TEST_CASE("Sandbox: keys ask for the commands of the scene")
{
    Fixture fixture;
    fixture.KeyDown(Key::R);
    fixture.KeyDown(Key::F2);
    fixture.KeyDown(Key::N);
    fixture.KeyDown(Key::O);
    const SandboxCommands commands = fixture.Frame();
    CHECK(commands.resetCamera);
    CHECK(commands.cycleDebugView);
    CHECK(commands.toggleNight);
    CHECK(commands.selectNext);
    CHECK_FALSE(fixture.Frame().resetCamera); // Only in the frame of the press.
}

TEST_CASE("Sandbox: a gamepad asks for the same")
{
    Fixture fixture;
    fixture.source.Connect(3, "Test pad");
    fixture.Frame();

    core::GamepadState& pad = fixture.source.GetState(3);
    pad.buttons.set(static_cast<std::size_t>(GamepadButton::West));
    pad.buttons.set(static_cast<std::size_t>(GamepadButton::South));
    const SandboxCommands commands = fixture.Frame();
    CHECK(commands.cycleVSync);
    CHECK(commands.resetCamera);
    CHECK_FALSE(commands.quit);

    pad.buttons.reset();
    pad.buttons.set(static_cast<std::size_t>(GamepadButton::Start));
    CHECK(fixture.Frame().quit);
}
