#include "Device/DeviceImpl.h"

#include "Device/AsciiText.h"
#include "Device/DeviceConfig.h"
#include "Device/GpuProfile.h"
#include "Device/GpuSelector.h"
#include "Device/PipelineCacheCapture.h"
#include "Device/PipelineCreationHooks.h"
#include "Platform/Glfw/GlfwVulkan.h"
#include "Platform/Glfw/WindowSystemImpl.h"
#include "RhiLogCategories.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/DeviceDesc.h>
#include <RealityRHI/Platform/WindowSystem.h>

#include <nvrhi/validation.h>
#include <vulkan/vulkan.hpp>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <exception>
#include <string>
#include <string_view>
#include <vector>

namespace reality::rhi
{

namespace
{

#if defined(NDEBUG)
constexpr ValidationLevel kDefaultValidation = ValidationLevel::Off;
#else
constexpr ValidationLevel kDefaultValidation = ValidationLevel::Synchronization;
#endif

core::CVar<std::string> CVarGpu(
    "r.Device.Gpu", "", "Part of the name of the GPU to use. Empty: the best one.",
    core::CVarFlags::StartupOnly);

core::CVar<std::int32_t> CVarValidation(
    "r.Device.Validation", static_cast<std::int32_t>(kDefaultValidation),
    "0: off. 1: Khronos and NVRHI validation. 2: adds synchronization. 3: adds GPU assisted.",
    core::CVarFlags::StartupOnly | core::CVarFlags::DevelopmentOnly);

core::CVar<std::string> CVarDisabledFeatures(
    "r.Device.DisabledFeatures", "", "Optional device features to ignore, separated by commas.",
    core::CVarFlags::StartupOnly);

// The table of Vulkan functions is global: at most one Device.
std::atomic<bool> g_isDeviceAlive{false};

const char* ToText(GpuType type) noexcept
{
    switch (type)
    {
    case GpuType::Discrete:
        return "discrete";
    case GpuType::Integrated:
        return "integrated";
    case GpuType::Virtual:
        return "virtual";
    case GpuType::Cpu:
        return "CPU";
    case GpuType::Other:
        break;
    }
    return "other";
}

struct Candidate
{
    VkPhysicalDevice gpu = VK_NULL_HANDLE;
    DeviceConfig config;
};

// What the portability subset lacks, if anything.
void LogPortability(const PortabilityCaps& caps)
{
    const auto check = [](bool isSupported, const char* name)
    {
        if (!isSupported)
        {
            REALITY_LOG(LogRHI, Info, "Portability subset lacks: {}", name);
        }
    };

#define REALITY_CHECK(feature) check(caps.feature, #feature)

    REALITY_CHECK(constantAlphaColorBlendFactors);
    REALITY_CHECK(events);
    REALITY_CHECK(imageViewFormatReinterpretation);
    REALITY_CHECK(imageViewFormatSwizzle);
    REALITY_CHECK(imageView2DOn3DImage);
    REALITY_CHECK(multisampleArrayImage);
    REALITY_CHECK(mutableComparisonSamplers);
    REALITY_CHECK(pointPolygons);
    REALITY_CHECK(samplerMipLodBias);
    REALITY_CHECK(separateStencilMaskRef);
    REALITY_CHECK(shaderSampleRateInterpolationFunctions);
    REALITY_CHECK(tessellationIsolines);
    REALITY_CHECK(tessellationPointMode);
    REALITY_CHECK(triangleFans);
    REALITY_CHECK(vertexAttributeAccessBeyondStride);

#undef REALITY_CHECK

    REALITY_LOG(LogRHI, Info, "Min vertex stride alignment: {}", caps.minVertexStrideAlignment);
}

void LogCaps(const DeviceCaps& caps, const QueueFamilySelection& queues, ValidationLevel validation,
             bool canPresent, bool hasMemoryBudget)
{
    const GpuInfo& gpu = caps.gpu;
    REALITY_LOG(LogRHI, Info, "GPU: {} ({}, vendor {:#06x}, device {:#06x})", gpu.name, ToText(gpu.type),
                gpu.vendorId, gpu.deviceId);
    REALITY_LOG(LogRHI, Info, "Driver: {} {}; Vulkan {}.{}", gpu.driverName, gpu.driverInfo,
                gpu.vulkanMajor, gpu.vulkanMinor);
    REALITY_LOG(LogRHI, Info, "Device local memory: {} MiB", gpu.deviceLocalMemory >> 20);
    REALITY_LOG(LogRHI, Info, "Queue families: graphics {}, compute {}, copy {}; presentation: {}",
                queues.graphics, queues.compute ? std::to_string(*queues.compute) : "none",
                queues.copy ? std::to_string(*queues.copy) : "none", canPresent ? "yes" : "no");
    REALITY_LOG(LogRHI, Info, "Validation level: {}", static_cast<int>(validation));
    for (std::size_t index = 0; index < kDeviceFeatureCount; ++index)
    {
        const auto feature = static_cast<DeviceFeature>(index);
        REALITY_LOG(LogRHI, Info, "Feature {}: {}", ToString(feature), caps.Has(feature) ? "yes" : "no");
    }
    REALITY_LOG(LogRHI, Info, "Max 2D texture: {}; max anisotropy: {}", caps.maxTextureSize2D,
                caps.maxSamplerAnisotropy);
    REALITY_LOG(LogRHI, Info, "Largest allocation: {} MiB", caps.maxMemoryAllocationSize >> 20);
    REALITY_LOG(LogRHI, Info, "Max bindless textures: {}; max bindless buffers: {}",
                caps.maxBindlessTextures, caps.maxBindlessBuffers);
    REALITY_LOG(LogRHI, Info, "Memory budget: {}", hasMemoryBudget ? "yes" : "no");
    REALITY_LOG(LogRHI, Info, "Portability subset: {}", caps.isPortabilitySubset ? "yes" : "no");
    if (caps.isPortabilitySubset)
    {
        LogPortability(caps.portability);
    }
}

} // namespace

Device::Impl::Impl(DeviceMessageCounters* counters) noexcept
    : sink(counters)
{
}

Device::Impl::~Impl()
{
    if (nvrhiDevice)
    {
        WaitIdle();
        try
        {
            nvrhiDevice->runGarbageCollection();
        }
        catch (const std::exception& error)
        {
            REALITY_LOG(LogRHI, Error, "Releasing GPU resources failed: {}", error.what());
        }
    }
    nvrhiDevice = nullptr;
    vulkanDevice = nullptr;
    if (device != VK_NULL_HANDLE)
    {
        VULKAN_HPP_DEFAULT_DISPATCHER.vkDestroyDevice(device, nullptr);
    }
    if (m_isRegistered)
    {
        g_isDeviceAlive = false;
    }
}

DeviceCreateStatus Device::Impl::Initialize(const DeviceDesc& desc)
{
    if (g_isDeviceAlive.exchange(true))
    {
        REALITY_LOG(LogRHI, Error, "Only one Device can exist at a time");
        return DeviceCreateStatus::Failed;
    }
    m_isRegistered = true;

    const auto validation = static_cast<ValidationLevel>(
        std::clamp(CVarValidation.Get(), static_cast<std::int32_t>(ValidationLevel::Off),
                   static_cast<std::int32_t>(ValidationLevel::GpuAssisted)));
    const std::string preferred = CVarGpu.Get();
    const DeviceFeatureSet disabled = DeviceFeatureSet::Parse(CVarDisabledFeatures.Get());

    const bool needsPresentation =
        desc.windowSystem != nullptr && desc.windowSystem->GetPlatform() != WindowPlatform::Headless;
    std::span<const char* const> surfaceExtensions;
    if (needsPresentation)
    {
        desc.windowSystem->GetImpl().AssertOwnerThread();
        surfaceExtensions = GlfwVulkan::GetInstanceExtensions();
        if (surfaceExtensions.empty())
        {
            REALITY_LOG(LogRHI, Error, "Vulkan cannot present to this window system");
            return DeviceCreateStatus::VulkanUnavailable;
        }
    }

    const DeviceCreateStatus status = instance.Initialize(validation, surfaceExtensions);
    if (status != DeviceCreateStatus::Success)
    {
        return status;
    }

    const std::vector<VkPhysicalDevice> gpus = instance.EnumerateGpus();
    if (gpus.empty())
    {
        REALITY_LOG(LogRHI, Error, "No GPU with a Vulkan driver was found");
        return DeviceCreateStatus::VulkanUnavailable;
    }

    std::vector<Candidate> candidates;
    std::vector<GpuInfo> infos;
    bool hasRecentDriver = false;
    for (VkPhysicalDevice physicalDevice : gpus)
    {
        const GpuProfile profile =
            GpuProfile::Read(instance.GetHandle(), physicalDevice, needsPresentation);
        hasRecentDriver = hasRecentDriver || profile.info.vulkanMajor > 1 || profile.info.vulkanMinor >= 3;

        std::vector<std::string> missing;
        std::optional<DeviceConfig> config =
            DeviceConfig::Build(profile, disabled, needsPresentation, missing);
        if (!config)
        {
            for (const std::string& lack : missing)
            {
                REALITY_LOG(LogRHI, Warning, "GPU {} cannot be used, it lacks {}", profile.info.name, lack);
            }
            continue;
        }
        infos.push_back(profile.info);
        candidates.push_back({physicalDevice, std::move(*config)});
    }

    const std::optional<std::size_t> chosen = GpuSelector::Select(infos, preferred);
    if (!chosen)
    {
        REALITY_LOG(LogRHI, Error, "No compatible GPU was found");
        return hasRecentDriver ? DeviceCreateStatus::NoCompatibleGpu
                               : DeviceCreateStatus::VulkanUnavailable;
    }
    if (!AsciiText::ContainsIgnoreCase(infos[*chosen].name, preferred))
    {
        REALITY_LOG(LogRHI, Warning, "No compatible GPU matches \"{}\": using the best one", preferred);
    }

    gpu = candidates[*chosen].gpu;
    DeviceConfig& config = candidates[*chosen].config;
    caps = config.caps;
    canPresent = needsPresentation;
    hasMemoryBudget = config.hasMemoryBudget;

    if (!CreateDevice(config))
    {
        return DeviceCreateStatus::Failed;
    }
    CreateNvrhi(config);
    if (!nvrhiDevice)
    {
        REALITY_LOG(LogRHI, Error, "The NVRHI device could not be created");
        return DeviceCreateStatus::Failed;
    }

    LogCaps(caps, queues, instance.GetValidationLevel(), canPresent, hasMemoryBudget);
    return DeviceCreateStatus::Success;
}

bool Device::Impl::CreateDevice(DeviceConfig& config)
{
    auto& api = VULKAN_HPP_DEFAULT_DISPATCHER;
    queues = config.queues;

    const float priority = 1.0f;
    std::vector<VkDeviceQueueCreateInfo> queueInfos;
    const auto addQueue = [&](std::uint32_t family)
    {
        VkDeviceQueueCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        info.queueFamilyIndex = family;
        info.queueCount = 1;
        info.pQueuePriorities = &priority;
        queueInfos.push_back(info);
    };
    addQueue(queues.graphics);
    if (queues.compute)
    {
        addQueue(*queues.compute);
    }
    if (queues.copy)
    {
        addQueue(*queues.copy);
    }

    VkDeviceCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    info.pNext = &config.features.Link(config.caps.features, config.caps.isPortabilitySubset);
    info.queueCreateInfoCount = static_cast<std::uint32_t>(queueInfos.size());
    info.pQueueCreateInfos = queueInfos.data();
    info.enabledExtensionCount = static_cast<std::uint32_t>(config.extensions.size());
    info.ppEnabledExtensionNames = config.extensions.data();

    const VkResult result = api.vkCreateDevice(gpu, &info, nullptr, &device);
    if (result != VK_SUCCESS)
    {
        device = VK_NULL_HANDLE;
        REALITY_LOG(LogRHI, Error, "vkCreateDevice failed: {}",
                    vk::to_string(static_cast<vk::Result>(result)));
        return false;
    }
    api.init(vk::Device(device));
    PipelineCreationHooks::Install();

    for (const char* extension : config.extensions)
    {
        REALITY_LOG(LogRHI, Debug, "Device extension: {}", extension);
    }
    return true;
}

void Device::Impl::CreateNvrhi(const DeviceConfig& config)
{
    const auto& api = VULKAN_HPP_DEFAULT_DISPATCHER;
    // NVRHI takes pointers to mutable arrays.
    std::vector<const char*> instanceExtensions(instance.GetExtensions().begin(),
                                                instance.GetExtensions().end());
    std::vector<const char*> deviceExtensions = config.extensions;
    if (!config.caps.Has(DeviceFeature::RayTracingPipeline))
    {
        // With acceleration structures, NVRHI creates its upload memory also for shader binding tables, which are of the
        // other extension (VUID-VkBufferCreateInfo-None-09499). The engine does not build them without it, see
        // RayTracingSupport.
        std::erase_if(deviceExtensions, [](const char* name) {
            return std::string_view(name) == VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME;
        });
    }

    nvrhi::vulkan::DeviceDesc desc{};
    desc.errorCB = &sink;
    // Two timestamps each. Metal gives 4096 to a buffer of counters.
    desc.maxTimerQueries = 2048;
    desc.instance = instance.GetHandle();
    desc.physicalDevice = gpu;
    desc.device = device;
    api.vkGetDeviceQueue(device, queues.graphics, 0, &desc.graphicsQueue);
    desc.graphicsQueueIndex = static_cast<int>(queues.graphics);
    if (queues.compute)
    {
        api.vkGetDeviceQueue(device, *queues.compute, 0, &desc.computeQueue);
        desc.computeQueueIndex = static_cast<int>(*queues.compute);
    }
    if (queues.copy)
    {
        api.vkGetDeviceQueue(device, *queues.copy, 0, &desc.transferQueue);
        desc.transferQueueIndex = static_cast<int>(*queues.copy);
    }
    desc.instanceExtensions = instanceExtensions.data();
    desc.numInstanceExtensions = instanceExtensions.size();
    desc.deviceExtensions = deviceExtensions.data();
    desc.numDeviceExtensions = deviceExtensions.size();
    desc.bufferDeviceAddressSupported = config.features.vulkan12.bufferDeviceAddress == VK_TRUE;
    desc.descriptorBindingUniformBufferUpdateAfterBind =
        config.features.vulkan12.descriptorBindingUniformBufferUpdateAfterBind == VK_TRUE;

    {
        const PipelineCacheCapture capture;
        vulkanDevice = nvrhi::vulkan::createDevice(desc);
        pipelineCache = capture.Get();
    }
    if (!vulkanDevice)
    {
        return;
    }
    if (instance.GetValidationLevel() == ValidationLevel::Off)
    {
        nvrhiDevice = vulkanDevice.Get();
    }
    else
    {
        nvrhiDevice = nvrhi::validation::createValidationLayer(vulkanDevice);
    }
}

std::optional<GpuMemoryStats> Device::Impl::QueryMemory() const noexcept
{
    if (!hasMemoryBudget)
    {
        return std::nullopt;
    }
    VkPhysicalDeviceMemoryBudgetPropertiesEXT budget{};
    budget.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT;
    VkPhysicalDeviceMemoryProperties2 memory{};
    memory.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2;
    memory.pNext = &budget;
    VULKAN_HPP_DEFAULT_DISPATCHER.vkGetPhysicalDeviceMemoryProperties2(gpu, &memory);
    GpuMemoryStats stats;
    for (std::uint32_t heap = 0; heap < memory.memoryProperties.memoryHeapCount; ++heap)
    {
        if ((memory.memoryProperties.memoryHeaps[heap].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0)
        {
            stats.used += budget.heapUsage[heap];
            stats.budget += budget.heapBudget[heap];
        }
    }
    return stats;
}

bool Device::Impl::WaitIdle()
{
    try
    {
        if (nvrhiDevice->waitForIdle())
        {
            // Some drivers (seen on AMD for Windows) update the timeline semaphores, which is what
            // NVRHI event queries read, a little after vkDeviceWaitIdle returns. Wait for them too.
            const nvrhi::EventQueryHandle query = nvrhiDevice->createEventQuery();
            const auto waitFor = [this, &query](nvrhi::CommandQueue queue) {
                nvrhiDevice->resetEventQuery(query);
                nvrhiDevice->setEventQuery(query, queue);
                nvrhiDevice->waitEventQuery(query);
            };
            waitFor(nvrhi::CommandQueue::Graphics);
            if (queues.compute)
            {
                waitFor(nvrhi::CommandQueue::Compute);
            }
            if (queues.copy)
            {
                waitFor(nvrhi::CommandQueue::Copy);
            }
            return true;
        }
        REALITY_LOG(LogRHI, Error, "The GPU device was lost");
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "Waiting for the GPU failed: {}", error.what());
    }
    return false;
}

} // namespace reality::rhi
