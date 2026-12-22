#pragma once

// VkPhysicalDevicePortabilitySubsetFeaturesKHR and PropertiesKHR, which the Vulkan headers only have
// in the beta one.
//
// VK_ENABLE_BETA_EXTENSIONS must not be defined: it adds members to the table of functions of
// vulkan.hpp, which is shared with nvrhi_vk, and both have to see the same one. That is also why the
// values of VkStructureType of these structures are declared here.
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_beta.h>

namespace reality::rhi
{

inline constexpr auto kPortabilitySubsetFeaturesType = static_cast<VkStructureType>(1000163000);
inline constexpr auto kPortabilitySubsetPropertiesType = static_cast<VkStructureType>(1000163001);

} // namespace reality::rhi
