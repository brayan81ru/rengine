#include "Platform/Glfw/MonitorSelection.h"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstdint>

namespace reality::rhi
{

namespace
{

std::int64_t Overlap(int startA, int lengthA, int startB, int lengthB) noexcept
{
    return std::max(0, std::min(startA + lengthA, startB + lengthB) - std::max(startA, startB));
}

} // namespace

GLFWmonitor* SelectMonitor(GLFWwindow* window)
{
    GLFWmonitor* best = glfwGetPrimaryMonitor();
    if (glfwGetPlatform() == GLFW_PLATFORM_WAYLAND)
    {
        return best;
    }

    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    glfwGetWindowPos(window, &x, &y);
    glfwGetWindowSize(window, &width, &height);

    int count = 0;
    GLFWmonitor** const monitors = glfwGetMonitors(&count);
    std::int64_t bestArea = 0;
    for (int index = 0; index < count; ++index)
    {
        const GLFWvidmode* const video = glfwGetVideoMode(monitors[index]);
        if (video == nullptr)
        {
            continue;
        }

        int monitorX = 0;
        int monitorY = 0;
        glfwGetMonitorPos(monitors[index], &monitorX, &monitorY);
        const std::int64_t area = Overlap(x, width, monitorX, video->width)
            * Overlap(y, height, monitorY, video->height);
        if (area > bestArea)
        {
            bestArea = area;
            best = monitors[index];
        }
    }
    return best;
}

Window::Impl::Position CenteredPosition(GLFWmonitor* monitor, Extent2D size)
{
    if (monitor == nullptr || glfwGetPlatform() == GLFW_PLATFORM_WAYLAND)
    {
        return {};
    }

    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    glfwGetMonitorWorkarea(monitor, &x, &y, &width, &height);
    // Never above or left of the work area, so that the title bar stays reachable.
    return {x + std::max(0, (width - static_cast<int>(size.width)) / 2),
            y + std::max(0, (height - static_cast<int>(size.height)) / 2)};
}

} // namespace reality::rhi
