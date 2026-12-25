#pragma once

#include "Device/QueueFamilySelection.h"
#include "Device/VulkanFeatures.h"

#include <RealityRHI/Device/DeviceCaps.h>

#include <optional>
#include <string>
#include <vector>

namespace reality::rhi
{

struct GpuProfile;

// How to create the device on a GPU.
struct DeviceConfig
{
    // Decides it from the profile, without calling Vulkan. Nothing if the GPU lacks something
    // required: missing then has one readable entry for each thing it lacks.
    //
    // Required: Vulkan 1.3, a graphics family, VK_KHR_swapchain if needsPresentation, and the
    // features that NVRHI uses without checking them plus the ones the engine relies on everywhere.
    // The list is in the .cpp, with the reason for each one.
    //
    // Optional: DeviceFeature. One is enabled if all its extensions and Vulkan features are supported
    // and neither it nor one it implies is in disabled. An extension is never enabled without its
    // features, because NVRHI deduces the features from the list of extensions.
    //
    // features only has what the engine uses: it is never a copy of what the GPU supports, since some
    // features need others or cost performance.
    //
    // The exception is the portability subset: with that extension, everything it offers is enabled,
    // because each feature is something a full implementation always has, and caps.portability tells
    // what is missing. disabled does not affect it.
    static std::optional<DeviceConfig> Build(const GpuProfile& gpu, DeviceFeatureSet disabled,
                                             bool needsPresentation, std::vector<std::string>& missing);

    QueueFamilySelection queues;

    // Literals. Includes VK_KHR_portability_subset if the GPU has it, as Vulkan demands.
    std::vector<const char*> extensions;

    VulkanFeatures features; // To enable.
    DeviceCaps caps;
    bool hasMemoryBudget = false; // VK_EXT_memory_budget, which has no features.
};

} // namespace reality::rhi
