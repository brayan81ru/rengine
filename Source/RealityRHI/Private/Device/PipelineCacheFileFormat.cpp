#include "Device/PipelineCacheFileFormat.h"

#include <RealityCore/Hash/Fnv1a64.h>

#include <algorithm>
#include <cstring>
#include <functional>
#include <utility>

namespace reality::rhi
{

std::vector<std::byte> PipelineCacheFileFormat::Write(const PipelineCacheFileHeader& device,
                                                      std::span<const std::uint64_t> keys, std::uint32_t keyVersion,
                                                      std::span<const std::byte> data)
{
    PipelineCacheFileHeader header = device;
    header.m_dataSize = data.size();
    header.m_keyCount = keys.size();
    header.m_keyVersion = keyVersion;

    std::vector<std::byte> file(sizeof(header) + keys.size_bytes() + data.size());
    if (!keys.empty())
    {
        std::memcpy(file.data() + sizeof(header), keys.data(), keys.size_bytes());
    }
    if (!data.empty())
    {
        std::memcpy(file.data() + sizeof(header) + keys.size_bytes(), data.data(), data.size());
    }
    header.m_dataHash = core::Fnv1a64::Hash(std::span<const std::byte>(file).subspan(sizeof(header)));
    std::memcpy(file.data(), &header, sizeof(header));
    return file;
}

PipelineCacheLoadStatus PipelineCacheFileFormat::Read(std::span<const std::byte> file,
                                                      const PipelineCacheFileHeader& device,
                                                      std::span<const std::byte>& data,
                                                      std::vector<std::uint64_t>& keys, std::uint32_t& keyVersion)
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
    // Divided, so that a damaged count does not overflow.
    if (header.m_keyCount > contents.size() / sizeof(std::uint64_t))
    {
        return PipelineCacheLoadStatus::Corrupt;
    }
    const std::size_t keyBytes = static_cast<std::size_t>(header.m_keyCount) * sizeof(std::uint64_t);
    if (header.m_dataSize != contents.size() - keyBytes || header.m_dataHash != core::Fnv1a64::Hash(contents))
    {
        return PipelineCacheLoadStatus::Corrupt;
    }
    std::vector<std::uint64_t> read(static_cast<std::size_t>(header.m_keyCount));
    if (!read.empty())
    {
        std::memcpy(read.data(), contents.data(), keyBytes);
    }
    if (std::adjacent_find(read.begin(), read.end(), std::greater_equal<>()) != read.end())
    {
        return PipelineCacheLoadStatus::Corrupt;
    }
    keys = std::move(read);
    keyVersion = header.m_keyVersion;
    data = contents.subspan(keyBytes);
    return PipelineCacheLoadStatus::Loaded;
}

} // namespace reality::rhi
