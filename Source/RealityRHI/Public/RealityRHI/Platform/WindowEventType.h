#pragma once

#include <cstdint>

namespace reality::rhi
{

enum class WindowEventType : std::uint8_t
{
    // The user or Window::RequestClose asked to close it. The window stays open until its owner
    // destroys it; ignoring the event cancels the request.
    CloseRequested,
    // The framebuffer size differs from the last one reported. At most one per window and poll.
    FramebufferResized,
    FocusGained,
    FocusLost,
    // Not reported on Wayland, which does not tell the application.
    Iconified,
    Restored,
    // Files or folders were dropped on the window: take them with Window::TakeDroppedFiles. At most one per window and
    // poll.
    FilesDropped,
};

} // namespace reality::rhi
