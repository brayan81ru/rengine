#pragma once

#include <vulkan/vulkan.h>

#include <cstdint>
#include <span>

struct GLFWwindow;

namespace reality::rhi
{

// What GLFW knows about presenting with Vulkan on the current window system. Keeps the extensions of
// each operating system out of the device.
//
// Needs a WindowSystem that is not Headless. Main thread only.
struct GlfwVulkan
{
    // Instance extensions needed to create surfaces. Owned by GLFW: valid while the WindowSystem
    // exists. Empty if surfaces are not possible, which is an error for a device that presents.
    static std::span<const char* const> GetInstanceExtensions() noexcept;

    // instance must have those extensions enabled.
    static bool CanPresent(VkInstance instance, VkPhysicalDevice gpu, std::uint32_t queueFamily) noexcept;

    // Same condition. On success the caller owns the surface, which must be destroyed before the window
    // and the instance; otherwise it is VK_NULL_HANDLE. On macOS it modifies the view of the window.
    static VkResult CreateSurface(VkInstance instance, GLFWwindow* window, VkSurfaceKHR& surface) noexcept;
};

} // namespace reality::rhi
