#pragma once

#include "Platform/Glfw/WindowImpl.h"

struct GLFWmonitor;

namespace reality::rhi
{

// The monitor that contains most of the window, or the primary one if the platform does not tell
// where the window is. nullptr if there is no monitor.
GLFWmonitor* SelectMonitor(GLFWwindow* window);

// Position that centers a window of this size on the monitor.
Window::Impl::Position CenteredPosition(GLFWmonitor* monitor, Extent2D size);

} // namespace reality::rhi
