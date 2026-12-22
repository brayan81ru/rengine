#pragma once

#include <RealityCore/Input/InputEventType.h>
#include <RealityCore/Input/Key.h>
#include <RealityCore/Input/MouseButton.h>
#include <RealityCore/Math/Glm.h>

namespace reality::core
{

// Something that happened to the keyboard, the mouse or the focus. type tells which members are
// meaningful; the rest keep their default value. Build it with designated initializers:
//
//   InputEvent{.type = InputEventType::KeyPressed, .key = Key::W}
struct InputEvent
{
    InputEventType type = InputEventType::FocusLost;
    Key key = Key::Unknown;
    MouseButton mouseButton = MouseButton::Left;
    // Unicode, never a control character.
    char32_t codepoint = 0;
    // Positions are in screen coordinates relative to the client area of the focused window: origin
    // at the top left corner, +Y down. double because the position of a captured mouse is unbounded.
    glm::dvec2 vector{0.0, 0.0};
};

} // namespace reality::core
