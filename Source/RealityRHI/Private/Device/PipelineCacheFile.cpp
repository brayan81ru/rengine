#include <RealityRHI/Device/PipelineCacheFile.h>

#include "Device/DeviceImpl.h"
#include "Device/PipelineCacheFileFormat.h"
#include "RhiLogCategories.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityRHI/Device/Device.h>

#include <vulkan/vulkan.hpp>

#include <algorithm>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace reality::rhi
{

namespace
{

core::CVar<bool> CVarEnabled("r.PipelineCache.Enabled", true,
                             "Keeps the pipeline cache of the driver on disk between runs.",
                             core::CVarFlags::StartupOnly);

PipelineCacheFileHeader HeaderOf(VkPhysicalDevice gpu)
{
    VkPhysicalDeviceProperties properties{};
    VULKAN_HPP_DEFAULT_DISPATCHER.vkGetPhysicalDeviceProperties(gpu, &properties);
    PipelineCacheFileHeader header;
    header.m_vendorId = properties.vendorID;
    header.m_deviceId = properties.deviceID;
    header.m_driverVersion = properties.driverVersion;
    static_assert(VK_UUID_SIZE == 16);
    std::copy_n(properties.pipelineCacheUUID, VK_UUID_SIZE, header.m_pipelineCacheUuid.begin());
    return header;
}

bool Merge(VkDevice device, VkPipelineCache target, std::span<const std::byte> data)
{
    const auto& api = VULKAN_HPP_DEFAULT_DISPATCHER;
    VkPipelineCacheCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
    info.initialDataSize = data.size();
    info.pInitialData = data.data();
    VkPipelineCache source = VK_NULL_HANDLE;
    if (api.vkCreatePipelineCache(device, &info, nullptr, &source) != VK_SUCCESS)
    {
        return false;
    }
    const VkResult result = api.vkMergePipelineCaches(device, target, 1, &source);
    api.vkDestroyPipelineCache(device, source, nullptr);
    return result == VK_SUCCESS;
}

// Nothing if Vulkan fails.
std::optional<std::vector<std::byte>> ReadCache(VkDevice device, VkPipelineCache cache)
{
    const auto& api = VULKAN_HPP_DEFAULT_DISPATCHER;
    std::vector<std::byte> data;
    VkResult result = VK_INCOMPLETE;
    // It grows while other threads create pipelines: VK_INCOMPLETE asks for the size again.
    while (result == VK_INCOMPLETE)
    {
        std::size_t size = 0;
        result = api.vkGetPipelineCacheData(device, cache, &size, nullptr);
        if (result == VK_SUCCESS)
        {
            data.resize(size);
            result = api.vkGetPipelineCacheData(device, cache, &size, data.data());
            data.resize(size);
        }
    }
    if (result != VK_SUCCESS)
    {
        return std::nullopt;
    }
    return data;
}

std::string Name(const std::filesystem::path& file)
{
    return core::Paths::ToUtf8(file).value_or("(name that is not valid Unicode)");
}

} // namespace

PipelineCacheFile::PipelineCacheFile(Device& device, std::filesystem::path file)
    : m_device(device)
    , m_file(std::move(file))
    , m_isEnabled(CVarEnabled.Get())
{
}

PipelineCacheLoadStatus PipelineCacheFile::Load()
{
    if (!m_isEnabled)
    {
        REALITY_LOG(LogRHI, Info, "Pipeline cache: disabled");
        return PipelineCacheLoadStatus::Disabled;
    }
    const std::optional<std::vector<std::byte>> contents = core::FileSystem::ReadBinary(m_file);
    if (!contents)
    {
        REALITY_LOG(LogRHI, Info, "Pipeline cache: no file at {}", Name(m_file));
        return PipelineCacheLoadStatus::Missing;
    }

    const Device::Impl& impl = m_device.GetImpl();
    std::span<const std::byte> data;
    const PipelineCacheLoadStatus status =
        PipelineCacheFileFormat::Read(*contents, HeaderOf(impl.gpu), data);
    if (status == PipelineCacheLoadStatus::Incompatible)
    {
        REALITY_LOG(LogRHI, Info, "Pipeline cache: {} is of another GPU, driver or version ({} bytes)",
                    Name(m_file), contents->size());
        return status;
    }
    if (status != PipelineCacheLoadStatus::Loaded)
    {
        REALITY_LOG(LogRHI, Warning, "Pipeline cache: {} is damaged ({} bytes)", Name(m_file),
                    contents->size());
        return status;
    }
    if (impl.pipelineCache == VK_NULL_HANDLE || !Merge(impl.device, impl.pipelineCache, data))
    {
        REALITY_LOG(LogRHI, Warning, "Pipeline cache: Vulkan did not accept {} ({} bytes)", Name(m_file),
                    contents->size());
        return PipelineCacheLoadStatus::Failed;
    }
    m_hashOnDisk = core::Fnv1a64::Hash(data);
    REALITY_LOG(LogRHI, Info, "Pipeline cache: loaded {} bytes from {}", data.size(), Name(m_file));
    return PipelineCacheLoadStatus::Loaded;
}

PipelineCacheSaveStatus PipelineCacheFile::Save()
{
    if (!m_isEnabled)
    {
        return PipelineCacheSaveStatus::Disabled;
    }
    const Device::Impl& impl = m_device.GetImpl();
    std::optional<std::vector<std::byte>> data;
    if (impl.pipelineCache != VK_NULL_HANDLE)
    {
        data = ReadCache(impl.device, impl.pipelineCache);
    }
    if (!data)
    {
        REALITY_LOG(LogRHI, Warning, "Pipeline cache: Vulkan did not give its data");
        return PipelineCacheSaveStatus::Failed;
    }
    const std::uint64_t hash = core::Fnv1a64::Hash(std::span<const std::byte>(*data));
    if (m_hashOnDisk == hash)
    {
        return PipelineCacheSaveStatus::Unchanged;
    }
    const std::filesystem::path folder = m_file.parent_path();
    if ((!folder.empty() && !core::FileSystem::CreateDirectories(folder)) ||
        !core::FileSystem::WriteBinary(m_file, PipelineCacheFileFormat::Write(HeaderOf(impl.gpu), *data)))
    {
        REALITY_LOG(LogRHI, Warning, "Pipeline cache: {} could not be written", Name(m_file));
        return PipelineCacheSaveStatus::Failed;
    }
    m_hashOnDisk = hash;
    REALITY_LOG(LogRHI, Info, "Pipeline cache: saved {} bytes to {}", data->size(), Name(m_file));
    return PipelineCacheSaveStatus::Written;
}

} // namespace reality::rhi
