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
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace reality::rhi
{

namespace
{

core::CVar<bool> CVarEnabled("r.PipelineCache.Enabled", true,
                             "Keeps the pipeline cache of the driver on disk between runs.",
                             core::CVarFlags::StartupOnly);

core::CVar<std::int32_t> CVarMaxMegabytes("r.PipelineCache.MaxMegabytes", 512,
                                           "A larger pipeline cache file is discarded and compiled again.",
                                          core::CVarFlags::None, {.m_min = 0, .m_unit = "MB"});

core::CVar<std::int32_t> CVarSimulatedDriver("r.PipelineCache.SimulatedDriverVersion", 0,
                                             "If not 0, the version of the driver for the pipeline cache file.",
                                             core::CVarFlags::DevelopmentOnly);

// Loads that did not get to ConfirmLoad after which the file is discarded.
constexpr int kMaxFailedLoads = 2;

PipelineCacheFileHeader HeaderOf(VkPhysicalDevice gpu)
{
    VkPhysicalDeviceProperties properties{};
    VULKAN_HPP_DEFAULT_DISPATCHER.vkGetPhysicalDeviceProperties(gpu, &properties);
    PipelineCacheFileHeader header;
    header.m_vendorId = properties.vendorID;
    header.m_deviceId = properties.deviceID;
    const std::int32_t simulated = CVarSimulatedDriver.Get();
    header.m_driverVersion = simulated != 0 ? static_cast<std::uint32_t>(simulated) : properties.driverVersion;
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

std::filesystem::path FileOfGpu(const std::filesystem::path& folder, VkPhysicalDevice gpu)
{
    const PipelineCacheFileHeader header = HeaderOf(gpu);
    char name[64] = {};
    std::snprintf(name, sizeof(name), "Pipelines-%04x-%04x.cache", static_cast<unsigned>(header.m_vendorId),
                  static_cast<unsigned>(header.m_deviceId));
    return folder / name;
}

void Remove(const std::filesystem::path& file)
{
    std::error_code error;
    std::filesystem::remove(file, error);
}

} // namespace

PipelineCacheFile::PipelineCacheFile(Device& device, const std::filesystem::path& folder)
    : m_device(device)
    , m_file(FileOfGpu(folder, device.GetImpl().gpu))
    , m_marker(m_file)
    , m_isEnabled(CVarEnabled.Get())
{
    m_marker += ".loading";
}

void PipelineCacheFile::ConfirmLoad()
{
    if (m_isEnabled)
    {
        Remove(m_marker);
    }
}

std::span<const std::uint64_t> PipelineCacheFile::GetKeys(std::uint32_t keyVersion) const noexcept
{
    return keyVersion == m_keyVersion ? std::span<const std::uint64_t>(m_keys) : std::span<const std::uint64_t>();
}

PipelineCacheLoadStatus PipelineCacheFile::Load()
{
    if (!m_isEnabled)
    {
        REALITY_LOG(LogRHI, Info, "Pipeline cache: disabled");
        return PipelineCacheLoadStatus::Disabled;
    }
    const std::optional<std::string> marker = core::FileSystem::ReadText(m_marker);
    const int failedLoads = marker ? std::atoi(marker->c_str()) : 0;
    std::error_code error;
    const std::uintmax_t size = std::filesystem::file_size(m_file, error);
    const auto maxSize = static_cast<std::uintmax_t>(std::max(CVarMaxMegabytes.Get(), 0)) << 20;
    if (!error && (failedLoads >= kMaxFailedLoads || size > maxSize))
    {
        REALITY_LOG(LogRHI, Warning, "Pipeline cache: {} is discarded ({} bytes), {}", Name(m_file), size,
                    failedLoads >= kMaxFailedLoads ? "the last runs did not get to draw with it"
                                                   : "it is larger than r.PipelineCache.MaxMegabytes");
        Remove(m_file);
        Remove(m_marker);
        return PipelineCacheLoadStatus::Discarded;
    }
    const std::optional<std::vector<std::byte>> contents = core::FileSystem::ReadBinary(m_file);
    if (!contents)
    {
        REALITY_LOG(LogRHI, Info, "Pipeline cache: no file at {}", Name(m_file));
        return PipelineCacheLoadStatus::Missing;
    }

    const Device::Impl& impl = m_device.GetImpl();
    std::span<const std::byte> data;
    std::vector<std::uint64_t> keys;
    std::uint32_t keyVersion = 0;
    const PipelineCacheLoadStatus status =
        PipelineCacheFileFormat::Read(*contents, HeaderOf(impl.gpu), data, keys, keyVersion);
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
    // Before the driver sees the data. Best effort: without it there is only less protection.
    static_cast<void>(core::FileSystem::WriteText(m_marker, std::to_string(failedLoads + 1)));
    if (impl.pipelineCache == VK_NULL_HANDLE || !Merge(impl.device, impl.pipelineCache, data))
    {
        REALITY_LOG(LogRHI, Warning, "Pipeline cache: Vulkan did not accept {} ({} bytes)", Name(m_file),
                    contents->size());
        return PipelineCacheLoadStatus::Failed;
    }
    m_hashOnDisk = core::Fnv1a64::Hash(std::span<const std::byte>(*contents).subspan(sizeof(PipelineCacheFileHeader)));
    m_keys = std::move(keys);
    m_keyVersion = keyVersion;
    REALITY_LOG(LogRHI, Info, "Pipeline cache: loaded {} bytes from {}", data.size(), Name(m_file));
    return PipelineCacheLoadStatus::Loaded;
}

PipelineCacheSaveStatus PipelineCacheFile::Save(std::span<const std::uint64_t> keys, std::uint32_t keyVersion)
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
    const std::vector<std::byte> contents =
        PipelineCacheFileFormat::Write(HeaderOf(impl.gpu), keys, keyVersion, *data);
    PipelineCacheFileHeader header;
    std::memcpy(&header, contents.data(), sizeof(header));
    const std::uint64_t hash = header.m_dataHash;
    if (m_hashOnDisk == hash)
    {
        return PipelineCacheSaveStatus::Unchanged;
    }
    const std::filesystem::path folder = m_file.parent_path();
    if ((!folder.empty() && !core::FileSystem::CreateDirectories(folder)) ||
        !core::FileSystem::WriteBinary(m_file, contents))
    {
        REALITY_LOG(LogRHI, Warning, "Pipeline cache: {} could not be written", Name(m_file));
        return PipelineCacheSaveStatus::Failed;
    }
    m_hashOnDisk = hash;
    REALITY_LOG(LogRHI, Info, "Pipeline cache: saved {} bytes to {}", data->size(), Name(m_file));
    return PipelineCacheSaveStatus::Written;
}

} // namespace reality::rhi
