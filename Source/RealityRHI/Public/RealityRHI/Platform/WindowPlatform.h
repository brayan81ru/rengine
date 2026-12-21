#pragma once

#include <cstdint>

namespace reality::rhi
{

enum class WindowPlatform : std::uint8_t
{
    // The window system of the session: Win32, Cocoa, X11 or Wayland.
    Native,
    // Emulates one monitor without any window system, for tests and servers. Windows keep their
    // state and produce events, but cannot be presented to: there is no Vulkan surface.
    Headless,
};

} // namespace reality::rhi
