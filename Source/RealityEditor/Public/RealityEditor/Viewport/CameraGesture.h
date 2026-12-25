#pragma once

#include <cstdint>

namespace reality::editor
{

// What the user is doing with the camera, from the press of a button to its release.
enum class CameraGesture : std::uint8_t
{
    None,
    Fly, // Right button. The cursor is captured, and W A S D Q E move.
    Orbit, // Alt and left button.
    Pan, // Alt and middle button, or the middle one alone.
    Dolly, // Alt and right button.
};

} // namespace reality::editor
