#pragma once

#include "Device/PipelineCacheFileHeader.h"

#include <RealityRHI/Device/PipelineCacheLoadStatus.h>

#include <cstddef>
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
    static std::vector<std::byte> Write(const PipelineCacheFileHeader& device, std::span<const std::byte> data);

    // Loaded if the file is of this device and undamaged, and data is then the part of file after the header.
    // Otherwise Incompatible or Corrupt, and data is not changed.
    static PipelineCacheLoadStatus Read(std::span<const std::byte> file, const PipelineCacheFileHeader& device,
                                        std::span<const std::byte>& data);
};

} // namespace reality::rhi
