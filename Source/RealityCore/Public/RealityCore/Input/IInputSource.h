#pragma once

#include <RealityCore/Input/CursorMode.h>
#include <RealityCore/Input/GamepadState.h>
#include <RealityCore/Input/InputEvent.h>

#include <cstddef>
#include <span>
#include <string_view>

namespace reality::core
{

// Where input comes from: the window system, or a simulation in tests. It only reports what the
// devices do; InputSystem, its only consumer, turns that into the state games query.
//
// The keyboard and mouse are events, so that nothing is lost however short it is. Gamepads are read
// as snapshots, which is how operating systems offer them: connections, disconnections and button
// changes are deduced by InputSystem, not reported.
//
// Threads: every member belongs to the thread that owns the source (the Game Thread).
class IInputSource
{
public:
    static constexpr std::size_t kMaxGamepads = 16;

    virtual ~IInputSource() = default;

    // Events since the previous call, in order of arrival. The span is valid until the next call.
    // The first call starts the report: if the application already has the focus, its first events
    // are FocusGained and MouseWarped with the current position. Earlier events are not kept.
    virtual std::span<const InputEvent> TakeEvents() = 0;

    // Current state of the gamepad in the slot, in [0, kMaxGamepads). false, leaving state at rest,
    // if there is none or it is not a device with a known gamepad layout. A gamepad keeps its slot
    // while it is connected; a slot is reused after a disconnection.
    virtual bool ReadGamepad(std::size_t slot, GamepadState& state) = 0;

    // Name of the gamepad in UTF-8, to show it to the user; empty if there is none. Valid until the
    // next call to the source or to the window system: copy it.
    virtual std::string_view GetGamepadName(std::size_t slot) const = 0;

    // Takes effect at once and stays for every window, current or future. If the position changes
    // its meaning, the source queues MouseWarped. Failures are logged and not reported.
    virtual void SetCursorMode(CursorMode mode) = 0;
};

} // namespace reality::core
