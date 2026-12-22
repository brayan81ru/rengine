#pragma once

#include <RealityRHI/Device/PipelineCacheLoadStatus.h>
#include <RealityRHI/Device/PipelineCacheSaveStatus.h>

#include <cstdint>
#include <filesystem>
#include <optional>

namespace reality::rhi
{

class Device;

// Keeps on disk what the driver compiled, so that the next run creates the same pipelines faster. It covers
// every pipeline created through Device::GetNvrhi, whoever creates it.
//
// NVRHI creates one VkPipelineCache, always empty, and does not expose it. Device::Impl captures its handle;
// this class merges the file into it and reads it back.
//
// The file is only valid for the GPU and driver that wrote it. It has its own header, because drivers do not
// reliably reject the data of others or damaged data. Source: Kapoulkine, "Creating a Robust Pipeline Cache
// with Vulkan", 2019.
//
// CVar r.PipelineCache.Enabled, read once by the constructor: false neither reads nor writes the file.
// Defaults to true. StartupOnly.
//
// Ownership: the application, right after creating the Device; one for each Device.
// Lifetime: the Device must outlive it. The destructor does not save.
// Threads: Load as described there. Save on any thread, one call at a time, also while others create
// pipelines.
class PipelineCacheFile
{
public:
    // file: where the user can write, such as below core::PlatformPaths::UserDataDirectory. Its folder is
    // created by Save. Nothing is read yet.
    PipelineCacheFile(Device& device, std::filesystem::path file);

    PipelineCacheFile(const PipelineCacheFile&) = delete;
    PipelineCacheFile& operator=(const PipelineCacheFile&) = delete;

    // Call it once, before creating any pipeline: Vulkan does not allow merging while the cache is in use.
    // Logs the result, with the size: a warning for Corrupt and Failed, information for the others.
    PipelineCacheLoadStatus Load();

    // Writes the pipelines created so far, plus what was loaded. After creating the ones of the start, so
    // that a crash does not lose them, and when closing. Not for every frame: it copies the whole cache and
    // flushes the disk. Failed is logged as a warning.
    PipelineCacheSaveStatus Save();

private:
    Device& m_device;
    std::filesystem::path m_file;
    std::optional<std::uint64_t> m_hashOnDisk; // Of the data. Nothing if the file has nothing usable.
    bool m_isEnabled;
};

} // namespace reality::rhi
