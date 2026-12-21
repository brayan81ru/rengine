#pragma once

#include <cstdint>

namespace reality::rhi
{

enum class WindowMode : std::uint8_t
{
    Windowed,
    // Covers one monitor at its current video mode. The video mode is never changed: the render
    // resolution belongs to the renderer, not to the monitor.
    Fullscreen,
};

} // namespace reality::rhi
