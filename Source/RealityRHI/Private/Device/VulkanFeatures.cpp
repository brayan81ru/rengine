#include "Device/VulkanFeatures.h"

namespace reality::rhi
{

VulkanFeatures::VulkanFeatures() noexcept
{
    core.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    vulkan11.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
    vulkan12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
    vulkan13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    depthClip.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_CLIP_ENABLE_FEATURES_EXT;
    meshShader.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_FEATURES_EXT;
    accelerationStructure.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR;
    rayQuery.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR;
    rayTracingPipeline.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR;
    portability.sType = kPortabilitySubsetFeaturesType;
}

VkPhysicalDeviceFeatures2& VulkanFeatures::Link(DeviceFeatureSet extensions,
                                                bool hasPortabilitySubset) noexcept
{
    void** next = &core.pNext;
    const auto append = [&next](auto& structure)
    {
        *next = &structure;
        next = &structure.pNext;
    };

    append(vulkan11);
    append(vulkan12);
    append(vulkan13);
    if (extensions.Has(DeviceFeature::DepthClipDisable))
    {
        append(depthClip);
    }
    if (extensions.Has(DeviceFeature::MeshShader))
    {
        append(meshShader);
    }
    if (extensions.Has(DeviceFeature::AccelerationStructure))
    {
        append(accelerationStructure);
    }
    if (extensions.Has(DeviceFeature::RayQuery))
    {
        append(rayQuery);
    }
    if (extensions.Has(DeviceFeature::RayTracingPipeline))
    {
        append(rayTracingPipeline);
    }
    if (hasPortabilitySubset)
    {
        append(portability);
    }
    *next = nullptr;
    return core;
}

} // namespace reality::rhi
