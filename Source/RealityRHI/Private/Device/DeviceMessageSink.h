#pragma once

#include <nvrhi/nvrhi.h>
#include <vulkan/vulkan.h>

namespace reality::rhi
{

struct DeviceMessageCounters;

// Receives the messages of Vulkan and NVRHI, logs them in LogRHI and counts them.
//
// Severity: errors and warnings keep theirs; NVRHI Fatal counts as an error; the rest is logged as
// Debug and not counted. Vulkan messages that are only of type GENERAL come from the loader and from
// layers of other programs, so their errors are logged and counted as warnings.
//
// Lifetime: must outlive the Vulkan instance and the NVRHI device, which keep a pointer to it.
// Threads: any, concurrently. Never throws and never calls Vulkan, as required inside a callback.
class DeviceMessageSink final : public nvrhi::IMessageCallback
{
public:
    // counters may be nullptr.
    explicit DeviceMessageSink(DeviceMessageCounters* counters) noexcept;

    // From NVRHI and its validation layer.
    void message(nvrhi::MessageSeverity severity, const char* messageText) noexcept override;

    // Settings of a debug messenger that calls this object with errors and warnings. For
    // vkCreateDebugUtilsMessengerEXT and for the pNext of VkInstanceCreateInfo, which is what covers
    // vkCreateInstance and vkDestroyInstance.
    VkDebugUtilsMessengerCreateInfoEXT GetMessengerInfo() noexcept;

private:
    // userData is the DeviceMessageSink. Always returns VK_FALSE.
    static VKAPI_ATTR VkBool32 VKAPI_CALL OnVulkanMessage(
        VkDebugUtilsMessageSeverityFlagBitsEXT severity, VkDebugUtilsMessageTypeFlagsEXT types,
        const VkDebugUtilsMessengerCallbackDataEXT* data, void* userData) noexcept;

    DeviceMessageCounters* m_counters;
};

} // namespace reality::rhi
