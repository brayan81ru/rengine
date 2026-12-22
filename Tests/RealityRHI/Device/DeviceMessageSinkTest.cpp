#include "Device/DeviceMessageSink.h"

#include <RealityRHI/Device/DeviceMessageCounters.h>

#include <doctest/doctest.h>

using namespace reality::rhi;

namespace
{

// Calls the sink as the loader does.
void Send(DeviceMessageSink& sink, VkDebugUtilsMessageSeverityFlagBitsEXT severity,
          VkDebugUtilsMessageTypeFlagsEXT types)
{
    const VkDebugUtilsMessengerCreateInfoEXT info = sink.GetMessengerInfo();
    VkDebugUtilsMessengerCallbackDataEXT data{};
    data.pMessage = "test message";
    CHECK(info.pfnUserCallback(severity, types, &data, info.pUserData) == VK_FALSE);
}

} // namespace

TEST_CASE("NVRHI messages are counted by severity")
{
    DeviceMessageCounters counters;
    DeviceMessageSink sink(&counters);

    sink.message(nvrhi::MessageSeverity::Info, "info");
    sink.message(nvrhi::MessageSeverity::Warning, "warning");
    sink.message(nvrhi::MessageSeverity::Error, "error");
    sink.message(nvrhi::MessageSeverity::Fatal, "fatal {}");

    CHECK(counters.errors == 2);
    CHECK(counters.warnings == 1);
}

TEST_CASE("Vulkan errors that are only general count as warnings")
{
    DeviceMessageCounters counters;
    DeviceMessageSink sink(&counters);

    Send(sink, VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT, VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT);
    CHECK(counters.errors == 0);
    CHECK(counters.warnings == 1);

    Send(sink, VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
         VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT);
    Send(sink, VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
         VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT);
    CHECK(counters.errors == 2);

    Send(sink, VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT,
         VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT);
    CHECK(counters.warnings == 2);
}

TEST_CASE("Counters are optional")
{
    DeviceMessageSink sink(nullptr);
    sink.message(nvrhi::MessageSeverity::Error, nullptr);
    Send(sink, VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT, VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT);
}
