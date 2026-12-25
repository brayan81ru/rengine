#pragma once

#include "Device/DeviceMessageSink.h"
#include "Device/QueueFamilySelection.h"
#include "Device/VulkanInstance.h"

#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceCaps.h>

#include <nvrhi/vulkan.h>
#include <vulkan/vulkan.h>

#include <optional>

namespace reality::rhi
{

struct DeviceConfig;

// The Vulkan side of a Device, for the rest of RealityRHI: the swapchain, upscalers and latency.
struct Device::Impl
{
    explicit Impl(DeviceMessageCounters* counters) noexcept;

    // Waits for the GPU and releases NVRHI, the device and the instance, in that order. Also correct
    // if Initialize failed at any point.
    ~Impl();

    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;

    // Reads the CVars and does the work of Device::Create. Call it once. May throw, as NVRHI does:
    // Device::Create is what turns exceptions into DeviceCreateStatus::Failed.
    DeviceCreateStatus Initialize(const DeviceDesc& desc);

    bool WaitIdle();

    std::optional<GpuMemoryStats> QueryMemory() const noexcept;

    // Destruction runs from the last member to the first one: the sink goes last.
    DeviceMessageSink sink;
    VulkanInstance instance{sink};

    VkPhysicalDevice gpu = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    QueueFamilySelection queues;

    // Without the validation layer: semaphores and native handles are only here.
    nvrhi::vulkan::DeviceHandle vulkanDevice;
    // What Device::GetNvrhi returns: vulkanDevice or its validation layer.
    nvrhi::DeviceHandle nvrhiDevice;

    // The one of NVRHI, which owns it, for PipelineCacheFile.
    VkPipelineCache pipelineCache = VK_NULL_HANDLE;

    DeviceCaps caps;
    bool canPresent = false;
    bool hasMemoryBudget = false; // VK_EXT_memory_budget is enabled.

private:
    // Creates the device and its queues, and loads its functions in the table of VulkanInstance.
    bool CreateDevice(DeviceConfig& config);
    void CreateNvrhi(const DeviceConfig& config);

    bool m_isRegistered = false; // Holds the right to be the only Device of the process.
};

} // namespace reality::rhi
