#include "AllocationCounter.h"
#include "FakeInputSource.h"

#include <RealityCore/Input/InputSystem.h>

#include <doctest/doctest.h>

using namespace reality::core;

namespace
{

InputEvent Focus(bool isFocused)
{
    return {.type = isFocused ? InputEventType::FocusGained : InputEventType::FocusLost};
}

InputEvent KeyEvent(Key key, bool isPressed)
{
    return {.type = isPressed ? InputEventType::KeyPressed : InputEventType::KeyReleased, .key = key};
}

InputEvent ButtonEvent(MouseButton button, bool isPressed)
{
    return {.type = isPressed ? InputEventType::MouseButtonPressed : InputEventType::MouseButtonReleased,
            .mouseButton = button};
}

InputEvent VectorEvent(InputEventType type, double x, double y)
{
    return {.type = type, .vector = {x, y}};
}

} // namespace

TEST_CASE("Keys change in Update and their edges last one frame")
{
    FakeInputSource source;
    InputSystem input(source);
    source.Push(Focus(true));
    source.Push(KeyEvent(Key::W, true));
    CHECK_FALSE(input.IsKeyDown(Key::W));

    input.Update();
    CHECK(input.HasFocus());
    CHECK(input.IsKeyDown(Key::W));
    CHECK(input.WasKeyPressed(Key::W));
    CHECK_FALSE(input.WasKeyReleased(Key::W));

    input.Update();
    CHECK(input.IsKeyDown(Key::W));
    CHECK_FALSE(input.WasKeyPressed(Key::W));

    source.Push(KeyEvent(Key::W, false));
    input.Update();
    CHECK_FALSE(input.IsKeyDown(Key::W));
    CHECK(input.WasKeyReleased(Key::W));

    input.Update();
    CHECK_FALSE(input.WasKeyReleased(Key::W));
}

TEST_CASE("A press shorter than a frame is not lost")
{
    FakeInputSource source;
    InputSystem input(source);
    source.Push(KeyEvent(Key::Space, true));
    source.Push(KeyEvent(Key::Space, false));
    source.Push(ButtonEvent(MouseButton::Left, true));
    source.Push(ButtonEvent(MouseButton::Left, false));
    input.Update();
    CHECK(input.WasKeyPressed(Key::Space));
    CHECK(input.WasKeyReleased(Key::Space));
    CHECK_FALSE(input.IsKeyDown(Key::Space));
    CHECK(input.WasMouseButtonPressed(MouseButton::Left));
    CHECK(input.WasMouseButtonReleased(MouseButton::Left));
    CHECK_FALSE(input.IsMouseButtonDown(MouseButton::Left));
}

TEST_CASE("Losing the focus releases keys and mouse buttons")
{
    FakeInputSource source;
    InputSystem input(source);
    source.Push(Focus(true));
    source.Push(KeyEvent(Key::A, true));
    source.Push(ButtonEvent(MouseButton::Right, true));
    input.Update();

    source.Push(Focus(false));
    input.Update();
    CHECK_FALSE(input.HasFocus());
    CHECK_FALSE(input.IsKeyDown(Key::A));
    CHECK(input.WasKeyReleased(Key::A));
    CHECK_FALSE(input.IsMouseButtonDown(MouseButton::Right));
    CHECK(input.WasMouseButtonReleased(MouseButton::Right));

    source.Push(Focus(true));
    input.Update();
    CHECK_FALSE(input.IsKeyDown(Key::A));
}

TEST_CASE("Mouse movement adds to the delta and warps do not")
{
    FakeInputSource source;
    InputSystem input(source);
    source.Push(VectorEvent(InputEventType::MouseWarped, 100.0, 50.0));
    input.Update();
    CHECK(input.GetMousePosition() == glm::vec2(100.0f, 50.0f));
    CHECK(input.GetMouseDelta() == glm::vec2(0.0f, 0.0f));

    source.Push(VectorEvent(InputEventType::MouseMoved, 110.0, 45.0));
    source.Push(VectorEvent(InputEventType::MouseMoved, 115.0, 40.0));
    source.Push(VectorEvent(InputEventType::MouseWarped, 0.0, 0.0));
    source.Push(VectorEvent(InputEventType::MouseMoved, 1.0, 2.0));
    source.Push(VectorEvent(InputEventType::MouseScrolled, 0.0, 1.0));
    source.Push(VectorEvent(InputEventType::MouseScrolled, 0.5, 1.0));
    input.Update();
    CHECK(input.GetMouseDelta() == glm::vec2(16.0f, -8.0f));
    CHECK(input.GetMousePosition() == glm::vec2(1.0f, 2.0f));
    CHECK(input.GetScrollDelta() == glm::vec2(0.5f, 2.0f));

    input.Update();
    CHECK(input.GetMouseDelta() == glm::vec2(0.0f, 0.0f));
    CHECK(input.GetScrollDelta() == glm::vec2(0.0f, 0.0f));
    CHECK(input.GetMousePosition() == glm::vec2(1.0f, 2.0f));
}

TEST_CASE("Text lasts one frame")
{
    FakeInputSource source;
    InputSystem input(source);
    source.Push({.type = InputEventType::TextEntered, .codepoint = U'ñ'});
    source.Push({.type = InputEventType::TextEntered, .codepoint = U'\U0001F3AE'});
    input.Update();
    CHECK(input.GetText() == std::u32string_view(U"ñ\U0001F3AE"));
    input.Update();
    CHECK(input.GetText().empty());
}

TEST_CASE("The cursor mode is forwarded to the source")
{
    FakeInputSource source;
    InputSystem input(source);
    input.SetCursorMode(CursorMode::Captured);
    CHECK(input.GetCursorMode() == CursorMode::Captured);
    CHECK(source.GetCursorMode() == CursorMode::Captured);

    input.SetCursorMode(static_cast<CursorMode>(200));
    CHECK(input.GetCursorMode() == CursorMode::Captured);
    CHECK(source.GetCursorModeCalls() == 1);
}

TEST_CASE("Queries outside an enum or a slot read as nothing")
{
    FakeInputSource source;
    InputSystem input(source);
    source.Push(KeyEvent(Key::Unknown, true));
    source.Push(KeyEvent(static_cast<Key>(5000), true));
    input.Update();
    CHECK_FALSE(input.IsKeyDown(Key::Unknown));
    CHECK_FALSE(input.IsKeyDown(static_cast<Key>(5000)));
    CHECK_FALSE(input.IsMouseButtonDown(MouseButton::Count));

    constexpr std::size_t kOutside = InputSystem::kMaxGamepads;
    CHECK_FALSE(input.IsGamepadConnected(kOutside));
    CHECK_FALSE(input.WasGamepadConnected(kOutside));
    CHECK_FALSE(input.WasGamepadDisconnected(kOutside));
    CHECK_FALSE(input.IsGamepadButtonDown(kOutside, GamepadButton::South));
    CHECK(input.GetGamepadName(kOutside).empty());
    CHECK(input.GetGamepadAxis(0, GamepadAxis::Count) == 0.0f);
}

TEST_CASE("Updating without new gamepads does not allocate")
{
    FakeInputSource source;
    InputSystem input(source);
    source.Connect(0, "A gamepad with a name long enough to need the heap");
    const auto frame = [&source, &input]
    {
        source.Push(Focus(true));
        source.Push({.type = InputEventType::TextEntered, .codepoint = U'a'});
        source.Push(KeyEvent(Key::W, true));
        const std::size_t before = AllocationCounter::GetCount();
        input.Update();
        return AllocationCounter::GetCount() - before;
    };
    // The first frames grow the buffers, the two of the fake source included.
    frame();
    frame();
    frame();
    CHECK(frame() == 0);
}
