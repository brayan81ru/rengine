#include "Device/GpuProfile.h"

#include "Device/VulkanEnumerate.h"
#include "Platform/Glfw/GlfwVulkan.h"

#include <vulkan/vulkan.hpp>

#include <algorithm>

namespace reality::rhi
{

namespace
{

GpuType ToGpuType(VkPhysicalDeviceType type) noexcept
{
    switch (type)
    {
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
        return GpuType::Discrete;
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
        return GpuType::Integrated;
    case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
        return GpuType::Virtual;
    case VK_PHYSICAL_DEVICE_TYPE_CPU:
        return GpuType::Cpu;
    default:
        return GpuType::Other;
    }
}

std::uint64_t LargestDeviceLocalHeap(VkPhysicalDevice gpu)
{
    VkPhysicalDeviceMemoryProperties memory{};
    VULKAN_HPP_DEFAULT_DISPATCHER.vkGetPhysicalDeviceMemoryProperties(gpu, &memory);

    std::uint64_t largest = 0;
    for (std::uint32_t index = 0; index < memory.memoryHeapCount; ++index)
    {
        if ((memory.memoryHeaps[index].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0)
        {
            largest = std::max<std::uint64_t>(largest, memory.memoryHeaps[index].size);
        }
    }
    return largest;
}

// The features whose Vulkan structure may be queried, because the GPU has its extension.
DeviceFeatureSet ExtensionStructures(const GpuProfile& profile)
{
    DeviceFeatureSet structures;
    const auto add = [&](DeviceFeature feature, const char* extension)
    {
        if (profile.HasExtension(extension))
        {
            structures.Add(feature);
        }
    };
    add(DeviceFeature::DepthClipDisable, VK_EXT_DEPTH_CLIP_ENABLE_EXTENSION_NAME);
    add(DeviceFeature::MeshShader, VK_EXT_MESH_SHADER_EXTENSION_NAME);
    add(DeviceFeature::AccelerationStructure, VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME);
    add(DeviceFeature::RayQuery, VK_KHR_RAY_QUERY_EXTENSION_NAME);
    add(DeviceFeature::RayTracingPipeline, VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME);
    return structures;
}

} // namespace

GpuProfile GpuProfile::Read(VkInstance instance, VkPhysicalDevice gpu, bool needsPresentation)
{
    const auto& api = VULKAN_HPP_DEFAULT_DISPATCHER;
    GpuProfile profile;

    VkPhysicalDeviceProperties properties{};
    api.vkGetPhysicalDeviceProperties(gpu, &properties);
    profile.info.name = properties.deviceName;
    profile.info.vendorId = properties.vendorID;
    profile.info.deviceId = properties.deviceID;
    profile.info.vulkanMajor = VK_API_VERSION_MAJOR(properties.apiVersion);
    profile.info.vulkanMinor = VK_API_VERSION_MINOR(properties.apiVersion);
    profile.info.type = ToGpuType(properties.deviceType);
    profile.info.deviceLocalMemory = LargestDeviceLocalHeap(gpu);

    const auto deviceExtensions = VulkanEnumerate<VkExtensionProperties>(
        [&](std::uint32_t* count, VkExtensionProperties* values)
        { return api.vkEnumerateDeviceExtensionProperties(gpu, nullptr, count, values); });
    profile.extensions.reserve(deviceExtensions.size());
    for (const VkExtensionProperties& extension : deviceExtensions)
    {
        profile.extensions.emplace_back(extension.extensionName);
    }

    std::uint32_t familyCount = 0;
    api.vkGetPhysicalDeviceQueueFamilyProperties(gpu, &familyCount, nullptr);
    std::vector<VkQueueFamilyProperties> familyProperties(familyCount);
    api.vkGetPhysicalDeviceQueueFamilyProperties(gpu, &familyCount, familyProperties.data());
    for (std::uint32_t index = 0; index < familyCount; ++index)
    {
        const bool canPresent = needsPresentation && GlfwVulkan::CanPresent(instance, gpu, index);
        profile.queueFamilies.push_back({familyProperties[index], canPresent});
    }

    profile.maxTextureSize2D = properties.limits.maxImageDimension2D;
    profile.maxSamplerAnisotropy = properties.limits.maxSamplerAnisotropy;

    if (properties.apiVersion < VK_API_VERSION_1_3)
    {
        return profile;
    }

    VkPhysicalDeviceDriverProperties driver{};
    driver.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES;
    VkPhysicalDeviceVulkan12Properties limits{};
    limits.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_PROPERTIES;
    limits.pNext = &driver;
    VkPhysicalDeviceVulkan11Properties limits11{};
    limits11.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_PROPERTIES;
    limits11.pNext = &limits;
    const bool isPortability = profile.HasExtension(VK_KHR_PORTABILITY_SUBSET_EXTENSION_NAME);
    VkPhysicalDevicePortabilitySubsetPropertiesKHR portability{};
    portability.sType = kPortabilitySubsetPropertiesType;
    if (isPortability)
    {
        driver.pNext = &portability;
    }
    VkPhysicalDeviceProperties2 properties2{};
    properties2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
    properties2.pNext = &limits11;
    api.vkGetPhysicalDeviceProperties2(gpu, &properties2);

    if (isPortability)
    {
        profile.minVertexStrideAlignment = portability.minVertexInputBindingStrideAlignment;
    }
    profile.info.driverName = driver.driverName;
    profile.info.driverInfo = driver.driverInfo;
    profile.maxMemoryAllocationSize = limits11.maxMemoryAllocationSize;
    profile.maxBindlessTextures = std::min({limits.maxPerStageDescriptorUpdateAfterBindSampledImages,
                                            limits.maxDescriptorSetUpdateAfterBindSampledImages,
                                            limits.maxPerStageUpdateAfterBindResources});
    profile.maxBindlessBuffers = std::min({limits.maxPerStageDescriptorUpdateAfterBindStorageBuffers,
                                           limits.maxDescriptorSetUpdateAfterBindStorageBuffers,
                                           limits.maxPerStageUpdateAfterBindResources});

    api.vkGetPhysicalDeviceFeatures2(
        gpu, &profile.features.Link(ExtensionStructures(profile), isPortability));
    return profile;
}

bool GpuProfile::HasExtension(std::string_view name) const noexcept
{
    return std::ranges::find(extensions, name) != extensions.end();
}

} // namespace reality::rhi
