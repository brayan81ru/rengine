#include "Device/PipelineCacheFileFormat.h"

#include <RealityCore/Hash/Fnv1a64.h>

#include <cstring>

namespace reality::rhi
{

std::vector<std::byte> PipelineCacheFileFormat::Write(const PipelineCacheFileHeader& device,
                                                      std::span<const std::byte> data)
{
    PipelineCacheFileHeader header = device;
    header.m_dataSize = data.size();
    header.m_dataHash = core::Fnv1a64::Hash(data);

    std::vector<std::byte> file(sizeof(header) + data.size());
    std::memcpy(file.data(), &header, sizeof(header));
    if (!data.empty())
    {
        std::memcpy(file.data() + sizeof(header), data.data(), data.size());
    }
    return file;
}

PipelineCacheLoadStatus PipelineCacheFileFormat::Read(std::span<const std::byte> file,
                                                      const PipelineCacheFileHeader& device,
                                                      std::span<const std::byte>& data)
{
    PipelineCacheFileHeader header;
    if (file.size() < sizeof(header))
    {
        return PipelineCacheLoadStatus::Corrupt;
    }
    std::memcpy(&header, file.data(), sizeof(header));
    if (header.m_magic != PipelineCacheFileHeader::kMagic)
    {
        return PipelineCacheLoadStatus::Corrupt;
    }
    if (header.m_formatVersion != PipelineCacheFileHeader::kFormatVersion)
    {
        return PipelineCacheLoadStatus::Incompatible;
    }
    if (header.m_headerSize != sizeof(header))
    {
        return PipelineCacheLoadStatus::Corrupt;
    }
    if (header.m_vendorId != device.m_vendorId || header.m_deviceId != device.m_deviceId ||
        header.m_driverVersion != device.m_driverVersion || header.m_pointerSize != device.m_pointerSize ||
        header.m_pipelineCacheUuid != device.m_pipelineCacheUuid)
    {
        return PipelineCacheLoadStatus::Incompatible;
    }
    const std::span<const std::byte> contents = file.subspan(sizeof(header));
    if (header.m_dataSize != contents.size() || header.m_dataHash != core::Fnv1a64::Hash(contents))
    {
        return PipelineCacheLoadStatus::Corrupt;
    }
    data = contents;
    return PipelineCacheLoadStatus::Loaded;
}

} // namespace reality::rhi
