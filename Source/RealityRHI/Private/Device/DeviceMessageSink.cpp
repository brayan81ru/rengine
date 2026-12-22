#include "Device/DeviceMessageSink.h"

#include "RhiLogCategories.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/DeviceMessageCounters.h>

namespace reality::rhi
{

DeviceMessageSink::DeviceMessageSink(DeviceMessageCounters* counters) noexcept
    : m_counters(counters)
{
}

void DeviceMessageSink::message(nvrhi::MessageSeverity severity, const char* messageText) noexcept
{
    const char* text = messageText != nullptr ? messageText : "";
    try
    {
        switch (severity)
        {
        case nvrhi::MessageSeverity::Error:
        case nvrhi::MessageSeverity::Fatal:
            if (m_counters != nullptr)
            {
                ++m_counters->errors;
            }
            REALITY_LOG(LogRHI, Error, "{}", text);
            break;
        case nvrhi::MessageSeverity::Warning:
            if (m_counters != nullptr)
            {
                ++m_counters->warnings;
            }
            REALITY_LOG(LogRHI, Warning, "{}", text);
            break;
        default:
            REALITY_LOG(LogRHI, Debug, "{}", text);
            break;
        }
    }
    catch (...)
    {
        // Formatting can run out of memory. The message is already counted.
    }
}

VkDebugUtilsMessengerCreateInfoEXT DeviceMessageSink::GetMessengerInfo() noexcept
{
    VkDebugUtilsMessengerCreateInfoEXT info{};
    info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    info.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT |
                           VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT;
    info.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    info.pfnUserCallback = &DeviceMessageSink::OnVulkanMessage;
    info.pUserData = this;
    return info;
}

VKAPI_ATTR VkBool32 VKAPI_CALL DeviceMessageSink::OnVulkanMessage(
    VkDebugUtilsMessageSeverityFlagBitsEXT severity, VkDebugUtilsMessageTypeFlagsEXT types,
    const VkDebugUtilsMessengerCallbackDataEXT* data, void* userData) noexcept
{
    nvrhi::MessageSeverity level = nvrhi::MessageSeverity::Info;
    if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT)
    {
        // Only GENERAL: from the loader or from layers of other programs, not from our use of Vulkan.
        level = types == VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT ? nvrhi::MessageSeverity::Warning
                                                                     : nvrhi::MessageSeverity::Error;
    }
    else if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT)
    {
        level = nvrhi::MessageSeverity::Warning;
    }

    static_cast<DeviceMessageSink*>(userData)->message(level, data != nullptr ? data->pMessage : nullptr);
    return VK_FALSE;
}

} // namespace reality::rhi
