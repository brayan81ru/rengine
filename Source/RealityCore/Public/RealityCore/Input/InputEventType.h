#pragma once

#include <cstdint>

namespace reality::core
{

// Each one names the members of InputEvent it uses.
enum class InputEventType : std::uint8_t
{
    // The application has the keyboard. Sources start without it.
    FocusGained,
    // Everything held on the keyboard and mouse is considered released.
    FocusLost,
    // key. Automatic repetitions are not reported.
    KeyPressed,
    KeyReleased,
    // codepoint. Includes the automatic repetitions of the keyboard.
    TextEntered,
    // mouseButton.
    MouseButtonPressed,
    MouseButtonReleased,
    // vector: new position. The difference with the previous one is movement of the mouse.
    MouseMoved,
    // vector: new position, not caused by the mouse: the focus or the cursor mode changed. It adds
    // no movement, so that cameras do not jump.
    MouseWarped,
    // vector: offset in steps of the wheel, or fractions of them on precise devices. +Y is away
    // from the user.
    MouseScrolled,
};

} // namespace reality::core
