#include "Device/VulkanInstance.h"

#include "Device/DeviceMessageSink.h"
#include "Device/VulkanEnumerate.h"
#include "RhiLogCategories.h"

#include <RealityCore/Log/Log.h>

#include <vulkan/vulkan.hpp>

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string_view>

VULKAN_HPP_DEFAULT_DISPATCH_LOADER_DYNAMIC_STORAGE

namespace reality::rhi
{

namespace
{

constexpr const char* kValidationLayer = "VK_LAYER_KHRONOS_validation";

std::vector<VkExtensionProperties> InstanceExtensionsOf(const char* layer)
{
    return VulkanEnumerate<VkExtensionProperties>(
        [layer](std::uint32_t* count, VkExtensionProperties* values) {
            return VULKAN_HPP_DEFAULT_DISPATCHER.vkEnumerateInstanceExtensionProperties(layer, count, values);
        });
}

bool Contains(const std::vector<VkExtensionProperties>& extensions, std::string_view name)
{
    return std::ranges::any_of(extensions, [name](const VkExtensionProperties& extension)
                               { return name == extension.extensionName; });
}

bool HasValidationLayer()
{
    const auto layers = VulkanEnumerate<VkLayerProperties>(
        [](std::uint32_t* count, VkLayerProperties* values)
        { return VULKAN_HPP_DEFAULT_DISPATCHER.vkEnumerateInstanceLayerProperties(count, values); });
    return std::ranges::any_of(layers, [](const VkLayerProperties& layer)
                               { return std::string_view{layer.layerName} == kValidationLayer; });
}

} // namespace

VulkanInstance::VulkanInstance(DeviceMessageSink& sink) noexcept
    : m_sink(sink)
{
}

VulkanInstance::~VulkanInstance()
{
    if (m_messenger != VK_NULL_HANDLE)
    {
        VULKAN_HPP_DEFAULT_DISPATCHER.vkDestroyDebugUtilsMessengerEXT(m_instance, m_messenger, nullptr);
    }
    if (m_instance != VK_NULL_HANDLE)
    {
        VULKAN_HPP_DEFAULT_DISPATCHER.vkDestroyInstance(m_instance, nullptr);
    }
    if (m_loader)
    {
        // The functions of the table go away with the library.
        VULKAN_HPP_DEFAULT_DISPATCHER = vk::detail::DispatchLoaderDynamic{};
    }
}

DeviceCreateStatus VulkanInstance::Initialize(ValidationLevel validation,
                                              std::span<const char* const> surfaceExtensions)
{
    PFN_vkGetInstanceProcAddr getInstanceProcAddr = nullptr;
    try
    {
        m_loader = std::make_unique<vk::detail::DynamicLoader>();
        getInstanceProcAddr =
            m_loader->getProcAddress<PFN_vkGetInstanceProcAddr>("vkGetInstanceProcAddr");
    }
    catch (const std::runtime_error& error)
    {
        REALITY_LOG(LogRHI, Error, "Vulkan is not available: {}", error.what());
        return DeviceCreateStatus::VulkanUnavailable;
    }
    if (getInstanceProcAddr == nullptr)
    {
        REALITY_LOG(LogRHI, Error, "The Vulkan library has no vkGetInstanceProcAddr");
        return DeviceCreateStatus::VulkanUnavailable;
    }

    auto& api = VULKAN_HPP_DEFAULT_DISPATCHER;
    api.init(getInstanceProcAddr);

    std::uint32_t version = VK_API_VERSION_1_0;
    if (api.vkEnumerateInstanceVersion != nullptr)
    {
        api.vkEnumerateInstanceVersion(&version);
    }
    if (version < VK_API_VERSION_1_3)
    {
        REALITY_LOG(LogRHI, Error, "Vulkan 1.3 is required and the loader has {}.{}: update the driver",
                    VK_API_VERSION_MAJOR(version), VK_API_VERSION_MINOR(version));
        return DeviceCreateStatus::VulkanUnavailable;
    }

    const std::vector<VkExtensionProperties> available = InstanceExtensionsOf(nullptr);
    std::vector<VkExtensionProperties> ofLayer;
    m_validation = validation;
    if (m_validation != ValidationLevel::Off)
    {
        if (HasValidationLayer())
        {
            ofLayer = InstanceExtensionsOf(kValidationLayer);
        }
        else
        {
            REALITY_LOG(LogRHI, Warning, "{} is not installed: running without validation",
                        kValidationLayer);
            m_validation = ValidationLevel::Off;
        }
    }
    const auto isAvailable = [&](const char* name)
    { return Contains(available, name) || Contains(ofLayer, name); };

    if (m_validation > ValidationLevel::Core && !isAvailable(VK_EXT_LAYER_SETTINGS_EXTENSION_NAME))
    {
        REALITY_LOG(LogRHI, Warning, "{} is not available: only core validation",
                    VK_EXT_LAYER_SETTINGS_EXTENSION_NAME);
        m_validation = ValidationLevel::Core;
    }

    m_extensions.assign(surfaceExtensions.begin(), surfaceExtensions.end());

    VkInstanceCreateFlags flags = 0;
    if (isAvailable(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME))
    {
        m_extensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
        flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
    }

    const bool wantsDebugUtils = validation != ValidationLevel::Off || !REALITY_SHIPPING;
    const bool hasDebugUtils = wantsDebugUtils && isAvailable(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    if (hasDebugUtils)
    {
        m_extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    }

    const void* next = nullptr;
    VkDebugUtilsMessengerCreateInfoEXT messenger = m_sink.GetMessengerInfo();
    if (hasDebugUtils)
    {
        messenger.pNext = next;
        next = &messenger;
    }

    const VkBool32 synchronization = m_validation >= ValidationLevel::Synchronization;
    const VkBool32 gpuAssisted = m_validation >= ValidationLevel::GpuAssisted;
    const VkLayerSettingEXT settings[] = {
        {kValidationLayer, "validate_sync", VK_LAYER_SETTING_TYPE_BOOL32_EXT, 1, &synchronization},
        {kValidationLayer, "gpuav_enable", VK_LAYER_SETTING_TYPE_BOOL32_EXT, 1, &gpuAssisted},
    };
    VkLayerSettingsCreateInfoEXT layerSettings{};
    layerSettings.sType = VK_STRUCTURE_TYPE_LAYER_SETTINGS_CREATE_INFO_EXT;
    layerSettings.settingCount = static_cast<std::uint32_t>(std::size(settings));
    layerSettings.pSettings = settings;
    if (m_validation > ValidationLevel::Core)
    {
        m_extensions.push_back(VK_EXT_LAYER_SETTINGS_EXTENSION_NAME);
        layerSettings.pNext = next;
        next = &layerSettings;
    }

    VkApplicationInfo application{};
    application.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    application.pEngineName = "Reality Engine";
    application.apiVersion = VK_API_VERSION_1_3;

    VkInstanceCreateInfo create{};
    create.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    create.pNext = next;
    create.flags = flags;
    create.pApplicationInfo = &application;
    if (m_validation != ValidationLevel::Off)
    {
        create.enabledLayerCount = 1;
        create.ppEnabledLayerNames = &kValidationLayer;
    }
    create.enabledExtensionCount = static_cast<std::uint32_t>(m_extensions.size());
    create.ppEnabledExtensionNames = m_extensions.data();

    const VkResult result = api.vkCreateInstance(&create, nullptr, &m_instance);
    if (result != VK_SUCCESS)
    {
        m_instance = VK_NULL_HANDLE;
        REALITY_LOG(LogRHI, Error, "vkCreateInstance failed: {}",
                    vk::to_string(static_cast<vk::Result>(result)));
        return result == VK_ERROR_INCOMPATIBLE_DRIVER ? DeviceCreateStatus::VulkanUnavailable
                                                      : DeviceCreateStatus::Failed;
    }
    api.init(vk::Instance(m_instance));

    if (hasDebugUtils)
    {
        messenger.pNext = nullptr;
        if (api.vkCreateDebugUtilsMessengerEXT(m_instance, &messenger, nullptr, &m_messenger) != VK_SUCCESS)
        {
            m_messenger = VK_NULL_HANDLE;
            REALITY_LOG(LogRHI, Warning, "The Vulkan debug messenger could not be created");
        }
    }
    return DeviceCreateStatus::Success;
}

std::vector<VkPhysicalDevice> VulkanInstance::EnumerateGpus() const
{
    return VulkanEnumerate<VkPhysicalDevice>(
        [this](std::uint32_t* count, VkPhysicalDevice* values)
        { return VULKAN_HPP_DEFAULT_DISPATCHER.vkEnumeratePhysicalDevices(m_instance, count, values); });
}

} // namespace reality::rhi
