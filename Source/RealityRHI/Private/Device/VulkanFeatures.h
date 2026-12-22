#pragma once

#include "Device/PortabilitySubsetTypes.h"

#include <RealityRHI/Device/DeviceFeatureSet.h>

#include <vulkan/vulkan.h>

namespace reality::rhi
{

// The Vulkan feature structures the engine knows, all off by default. Used to query what a GPU
// supports and to say what to enable.
//
// Copyable: the pNext pointers are only meaningful right after Link.
struct VulkanFeatures
{
    // Sets the sType of every structure.
    VulkanFeatures() noexcept;

    // Chains the structures and returns the first one, for vkGetPhysicalDeviceFeatures2 or for the
    // pNext of VkDeviceCreateInfo, with pEnabledFeatures null. The structures of an extension are
    // only included if extensions has its feature, and portability only if hasPortabilitySubset.
    // Valid until this object is moved or destroyed, or Link is called again.
    VkPhysicalDeviceFeatures2& Link(DeviceFeatureSet extensions, bool hasPortabilitySubset) noexcept;

    VkPhysicalDeviceFeatures2 core{};
    VkPhysicalDeviceVulkan11Features vulkan11{};
    VkPhysicalDeviceVulkan12Features vulkan12{};
    VkPhysicalDeviceVulkan13Features vulkan13{};

    // Of extensions.
    VkPhysicalDeviceDepthClipEnableFeaturesEXT depthClip{};
    VkPhysicalDeviceMeshShaderFeaturesEXT meshShader{};
    VkPhysicalDeviceAccelerationStructureFeaturesKHR accelerationStructure{};
    VkPhysicalDeviceRayQueryFeaturesKHR rayQuery{};
    VkPhysicalDeviceRayTracingPipelineFeaturesKHR rayTracingPipeline{};
    VkPhysicalDevicePortabilitySubsetFeaturesKHR portability{};
};

} // namespace reality::rhi
