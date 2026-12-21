#pragma once

#include <RealityRHI/Platform/WindowEventType.h>
#include <RealityRHI/Platform/WindowId.h>

namespace reality::rhi
{

// Something that happened to a window. It carries no data: query the window, whose state is already
// the latest one.
struct WindowEvent
{
    WindowId window = WindowId::Invalid;
    WindowEventType type = WindowEventType::CloseRequested;

    friend constexpr bool operator==(const WindowEvent&, const WindowEvent&) noexcept = default;
};

} // namespace reality::rhi
