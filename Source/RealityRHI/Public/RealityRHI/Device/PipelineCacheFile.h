#pragma once

#include <RealityRHI/Device/PipelineCacheLoadStatus.h>
#include <RealityRHI/Device/PipelineCacheSaveStatus.h>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <vector>

namespace reality::rhi
{

class Device;

// Keeps on disk what the driver compiled, so that the next run creates the same pipelines faster. It covers
// every pipeline created through Device::GetNvrhi, whoever creates it.
//
// NVRHI creates one VkPipelineCache, always empty, and does not expose it. Device::Impl captures its handle;
// this class merges the file into it and reads it back.
//
// There is one file for each GPU, Pipelines-<vendor>-<device>.cache, so that going back to a GPU compiles nothing. With
// the data it keeps the keys that the application gives, opaque numbers that say which pipelines the data has.
//
// The file is only valid for the GPU and driver that wrote it. It has its own header, because drivers do not
// reliably reject the data of others or damaged data. Source: Kapoulkine, "Creating a Robust Pipeline Cache
// with Vulkan", 2019.
//
// CVar r.PipelineCache.Enabled, read once by the constructor: false neither reads nor writes the file.
// Defaults to true. StartupOnly.
// CVar r.PipelineCache.MaxMegabytes, read by Load: a larger file is discarded, because Vulkan cannot remove old entries
// from a cache. Defaults to 512.
// CVar r.PipelineCache.SimulatedDriverVersion, DevelopmentOnly: if not 0, taken as the version of the driver, to try an
// update of the driver. Read by Load and Save.
//
// A cache that crashes the driver must not keep the game from starting: Load writes <file>.loading with a count, and
// ConfirmLoad removes it. After two loads without it, the file is discarded.
//
// Ownership: the application, right after creating the Device; one for each Device.
// Lifetime: the Device must outlive it. The destructor does not save.
// Threads: Load as described there. Save on any thread, one call at a time, also while others create
// pipelines.
class PipelineCacheFile
{
public:
    // folder: where the user can write, such as below core::PlatformPaths::UserDataDirectory, one for each program. It is
    // created by Save. Nothing is read yet.
    PipelineCacheFile(Device& device, const std::filesystem::path& folder);

    PipelineCacheFile(const PipelineCacheFile&) = delete;
    PipelineCacheFile& operator=(const PipelineCacheFile&) = delete;

    // Call it once, before creating any pipeline: Vulkan does not allow merging while the cache is in use.
    // Logs the result, with the size: a warning for Corrupt and Failed, information for the others.
    PipelineCacheLoadStatus Load();

    // Once the first frame has been presented, or when the program closes properly: what was loaded is not to blame.
    void ConfirmLoad();

    // Those of the loaded file, strictly increasing. Empty if nothing was loaded or they are of another keyVersion.
    std::span<const std::uint64_t> GetKeys(std::uint32_t keyVersion) const noexcept;

    const std::filesystem::path& GetPath() const noexcept { return m_file; }

    // Writes the pipelines created so far, plus what was loaded, and the keys. After creating the ones of the start, so
    // that a crash does not lose them, and when closing. Not for every frame: it copies the whole cache and
    // flushes the disk. Failed is logged as a warning.
    // keys: strictly increasing, those of pipelines that already exist.
    PipelineCacheSaveStatus Save(std::span<const std::uint64_t> keys = {}, std::uint32_t keyVersion = 0);

private:
    Device& m_device;
    std::filesystem::path m_file;
    std::filesystem::path m_marker; // <file>.loading.
    std::vector<std::uint64_t> m_keys; // Loaded.
    std::uint32_t m_keyVersion = 0;
    std::optional<std::uint64_t> m_hashOnDisk; // Of keys and data. Nothing if the file has nothing usable.
    bool m_isEnabled = false;
};

} // namespace reality::rhi
