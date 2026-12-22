#pragma once

#include <cstdint>

namespace reality::core
{

// Scripts use the values: add new modes only at the end.
enum class CursorMode : std::uint8_t
{
    Normal = 0,
    // Invisible over the windows of the application, but moves freely.
    Hidden,
    // Invisible and locked to the focused window, for cameras: the mouse moves without limits and
    // only its delta is meaningful. The system releases it while no window has the focus.
    Captured,
};

} // namespace reality::core
