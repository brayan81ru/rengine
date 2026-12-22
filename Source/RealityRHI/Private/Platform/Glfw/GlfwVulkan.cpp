#include "Platform/Glfw/GlfwVulkan.h"

// Vulkan goes first: GLFW declares its Vulkan functions only if the types exist.
#include <vulkan/vulkan.h>

#include <GLFW/glfw3.h>

namespace reality::rhi
{

std::span<const char* const> GlfwVulkan::GetInstanceExtensions() noexcept
{
    std::uint32_t count = 0;
    const char** extensions = glfwGetRequiredInstanceExtensions(&count);
    if (extensions == nullptr)
    {
        return {};
    }
    return {extensions, count};
}

bool GlfwVulkan::CanPresent(VkInstance instance, VkPhysicalDevice gpu, std::uint32_t queueFamily) noexcept
{
    return glfwGetPhysicalDevicePresentationSupport(instance, gpu, queueFamily) == GLFW_TRUE;
}

} // namespace reality::rhi
