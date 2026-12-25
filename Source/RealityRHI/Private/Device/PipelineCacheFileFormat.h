#pragma once

#include "Device/PipelineCacheFileHeader.h"

#include <RealityRHI/Device/PipelineCacheLoadStatus.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reality::rhi
{

// The bytes of a PipelineCacheFile, without Vulkan. device: a header with only the fields of the GPU and its
// driver set.
//
// Threads: safe from any thread.
class PipelineCacheFileFormat
{
public:
    // keys: strictly increasing.
    static std::vector<std::byte> Write(const PipelineCacheFileHeader& device, std::span<const std::uint64_t> keys,
                                        std::uint32_t keyVersion, std::span<const std::byte> data);

    // Loaded if the file is of this device and undamaged: data is then the end of file, and keys and keyVersion those
    // that it has. Otherwise Incompatible or Corrupt, and nothing is changed.
    static PipelineCacheLoadStatus Read(std::span<const std::byte> file, const PipelineCacheFileHeader& device,
                                        std::span<const std::byte>& data, std::vector<std::uint64_t>& keys,
                                        std::uint32_t& keyVersion);
};

} // namespace reality::rhi
