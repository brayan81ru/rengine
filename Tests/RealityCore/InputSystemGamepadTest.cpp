#include "FakeInputSource.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Input/InputSystem.h>

#include <doctest/doctest.h>

#include <cstddef>
#include <ostream>

using namespace reality::core;

namespace
{

constexpr std::size_t kSlot = 3;

GamepadState Holding(GamepadButton button)
{
    GamepadState state;
    state.buttons.set(static_cast<std::size_t>(button));
    return state;
}

void SetAxis(GamepadState& state, GamepadAxis axis, float value)
{
    state.axes[static_cast<std::size_t>(axis)] = value;
}

// Sets a CVar while alive.
class ScopedCVar
{
public:
    ScopedCVar(const char* name, const CVarValue& value)
        : m_name(name)
    {
        REQUIRE(CVarRegistry::Get().Set(name, value, CVarLayer::Runtime) == CVarSetResult::Applied);
    }
    ~ScopedCVar() { CVarRegistry::Get().Clear(m_name, CVarLayer::Runtime); }

    ScopedCVar(const ScopedCVar&) = delete;
    ScopedCVar& operator=(const ScopedCVar&) = delete;

private:
    const char* m_name;
};

struct FocusedInput
{
    FocusedInput() { source.Push({.type = InputEventType::FocusGained}); }

    FakeInputSource source;
    InputSystem input{source};
};

} // namespace

TEST_CASE("A gamepad present in the first update is reported as connected")
{
    FocusedInput f;
    f.source.Connect(0, "Pad");
    CHECK_FALSE(f.input.IsGamepadConnected(0));
    f.input.Update();
    CHECK(f.input.IsGamepadConnected(0));
    CHECK(f.input.WasGamepadConnected(0));
    CHECK(f.input.GetGamepadName(0) == "Pad");
}

TEST_CASE("A gamepad connected and disconnected while running is detected")
{
    FocusedInput f;
    f.input.Update();
    CHECK_FALSE(f.input.IsGamepadConnected(kSlot));

    f.source.Connect(kSlot, "Hot plugged", Holding(GamepadButton::South));
    f.input.Update();
    CHECK(f.input.IsGamepadConnected(kSlot));
    CHECK(f.input.WasGamepadConnected(kSlot));
    CHECK_FALSE(f.input.WasGamepadDisconnected(kSlot));
    CHECK(f.input.GetGamepadName(kSlot) == "Hot plugged");
    CHECK(f.input.IsGamepadButtonDown(kSlot, GamepadButton::South));
    CHECK(f.input.WasGamepadButtonPressed(kSlot, GamepadButton::South));
    CHECK_FALSE(f.input.IsGamepadConnected(0));

    f.input.Update();
    CHECK_FALSE(f.input.WasGamepadConnected(kSlot));
    CHECK_FALSE(f.input.WasGamepadButtonPressed(kSlot, GamepadButton::South));

    f.source.Disconnect(kSlot);
    f.input.Update();
    CHECK_FALSE(f.input.IsGamepadConnected(kSlot));
    CHECK(f.input.WasGamepadDisconnected(kSlot));
    CHECK_FALSE(f.input.IsGamepadButtonDown(kSlot, GamepadButton::South));
    CHECK(f.input.WasGamepadButtonReleased(kSlot, GamepadButton::South));
    CHECK(f.input.GetGamepadName(kSlot).empty());

    f.input.Update();
    CHECK_FALSE(f.input.WasGamepadDisconnected(kSlot));
    CHECK_FALSE(f.input.WasGamepadButtonReleased(kSlot, GamepadButton::South));

    f.source.Connect(kSlot, "Another");
    f.input.Update();
    CHECK(f.input.WasGamepadConnected(kSlot));
    CHECK(f.input.GetGamepadName(kSlot) == "Another");
}

TEST_CASE("Gamepads rest while there is no focus")
{
    FakeInputSource source;
    InputSystem input(source);
    GamepadState state = Holding(GamepadButton::Start);
    SetAxis(state, GamepadAxis::RightTrigger, 1.0f);
    source.Connect(0, "Pad", state);

    input.Update();
    CHECK(input.IsGamepadConnected(0));
    CHECK_FALSE(input.IsGamepadButtonDown(0, GamepadButton::Start));
    CHECK(input.GetGamepadAxis(0, GamepadAxis::RightTrigger) == 0.0f);

    source.Push({.type = InputEventType::FocusGained});
    input.Update();
    CHECK(input.IsGamepadButtonDown(0, GamepadButton::Start));
    CHECK(input.GetGamepadAxis(0, GamepadAxis::RightTrigger) == 1.0f);

    source.Push({.type = InputEventType::FocusLost});
    input.Update();
    CHECK(input.IsGamepadConnected(0));
    CHECK(input.WasGamepadButtonReleased(0, GamepadButton::Start));
    CHECK(input.GetGamepadAxis(0, GamepadAxis::RightTrigger) == 0.0f);

    const ScopedCVar readWithoutFocus("sys.Input.Gamepad.ReadWithoutFocus", true);
    input.Update();
    CHECK(input.IsGamepadButtonDown(0, GamepadButton::Start));
}

TEST_CASE("Dead zones come from CVars read in every update")
{
    FocusedInput f;
    GamepadState state;
    SetAxis(state, GamepadAxis::LeftX, 0.23f);
    SetAxis(state, GamepadAxis::RightY, -0.26f);
    SetAxis(state, GamepadAxis::LeftTrigger, 0.11f);
    f.source.Connect(0, "Pad", state);

    // Just inside the default dead zones.
    f.input.Update();
    CHECK(f.input.GetGamepadAxis(0, GamepadAxis::LeftX) == 0.0f);
    CHECK(f.input.GetGamepadAxis(0, GamepadAxis::RightY) == 0.0f);
    CHECK(f.input.GetGamepadAxis(0, GamepadAxis::LeftTrigger) == 0.0f);

    const ScopedCVar left("sys.Input.Gamepad.LeftStickDeadZone", 0.0f);
    const ScopedCVar right("sys.Input.Gamepad.RightStickDeadZone", 0.0f);
    const ScopedCVar trigger("sys.Input.Gamepad.TriggerDeadZone", 0.0f);
    f.input.Update();
    CHECK(f.input.GetGamepadAxis(0, GamepadAxis::LeftX) == doctest::Approx(0.23f));
    CHECK(f.input.GetGamepadAxis(0, GamepadAxis::RightY) == doctest::Approx(-0.26f));
    CHECK(f.input.GetGamepadAxis(0, GamepadAxis::LeftTrigger) == doctest::Approx(0.11f));
}
