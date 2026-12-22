#pragma once

#include <RealityRHI/Device/DeviceCreateStatus.h>
#include <RealityRHI/Device/ValidationLevel.h>

#include <vulkan/vulkan.h>

#include <memory>
#include <span>
#include <vector>

namespace vk::detail
{
class DynamicLoader;
}

namespace reality::rhi
{

class DeviceMessageSink;

// The Vulkan library, the instance and its debug messenger.
//
// VulkanInstance.cpp defines the storage of VULKAN_HPP_DEFAULT_DISPATCHER, the only table of Vulkan
// functions of the process, shared with NVRHI. Nothing links to the Vulkan loader: call Vulkan only
// through that table.
//
// Threads: main thread.
class VulkanInstance
{
public:
    // The sink must outlive this object.
    explicit VulkanInstance(DeviceMessageSink& sink) noexcept;
    ~VulkanInstance();

    VulkanInstance(const VulkanInstance&) = delete;
    VulkanInstance& operator=(const VulkanInstance&) = delete;

    // Success, VulkanUnavailable or Failed, with the reason logged. Call it once.
    //
    // surfaceExtensions: required, from GlfwVulkan; the strings must outlive this object. Empty if
    // the device does not present.
    //
    // Also enabled when available:
    // - VK_KHR_portability_enumeration and its instance flag, on any platform. Without them the
    //   loader hides MoltenVK.
    // - VK_EXT_debug_utils if validation is requested, or not Shipping, for the names of the objects.
    // - The Khronos layer, with validate_sync and gpuav_enable set through VK_EXT_layer_settings.
    DeviceCreateStatus Initialize(ValidationLevel validation,
                                  std::span<const char* const> surfaceExtensions);

    VkInstance GetHandle() const noexcept { return m_instance; }

    // Level in effect, which is lower than the requested one if something is missing.
    ValidationLevel GetValidationLevel() const noexcept { return m_validation; }

    // The enabled ones. NVRHI needs them to know whether it can name objects.
    std::span<const char* const> GetExtensions() const noexcept { return m_extensions; }

    // Every GPU, compatible or not, in the order of the driver. Empty on error.
    std::vector<VkPhysicalDevice> EnumerateGpus() const;

private:
    DeviceMessageSink& m_sink;
    std::unique_ptr<vk::detail::DynamicLoader> m_loader; // Destroyed after the instance.
    VkInstance m_instance = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT m_messenger = VK_NULL_HANDLE;
    ValidationLevel m_validation = ValidationLevel::Off;
    std::vector<const char*> m_extensions;
};

} // namespace reality::rhi
