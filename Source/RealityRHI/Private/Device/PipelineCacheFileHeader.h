#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::rhi
{

// First bytes of a PipelineCacheFile. They are followed by m_keyCount keys (uint64, strictly increasing) and then by the
// data of vkGetPipelineCacheData, m_dataSize bytes up to the end of the file. Little-endian.
//
// It is a cache of one machine, not an asset: any change here raises kFormatVersion, and older files are
// ignored instead of converted.
struct PipelineCacheFileHeader
{
    static constexpr std::uint32_t kMagic = 0x43505052; // "RPPC"
    static constexpr std::uint16_t kFormatVersion = 2;

    std::uint32_t m_magic = kMagic;
    std::uint16_t m_formatVersion = kFormatVersion;
    std::uint16_t m_headerSize = 72;
    std::uint64_t m_dataSize = 0;
    std::uint64_t m_dataHash = 0; // Fnv1a64 of the keys and the data.

    // Of VkPhysicalDeviceProperties. The driver version is here because not every driver changes the UUID
    // when it should.
    std::uint32_t m_vendorId = 0;
    std::uint32_t m_deviceId = 0;
    std::uint32_t m_driverVersion = 0;
    std::uint32_t m_pointerSize = static_cast<std::uint32_t>(sizeof(void*)); // Drivers of 32 and 64 bits may share the UUID.
    std::array<std::uint8_t, 16> m_pipelineCacheUuid{};

    std::uint64_t m_keyCount = 0;
    std::uint32_t m_keyVersion = 0; // Of whoever made the keys: opaque here.
    std::uint32_t m_reserved = 0;
};

static_assert(sizeof(PipelineCacheFileHeader) == 72);
static_assert(alignof(PipelineCacheFileHeader) == 8);
static_assert(offsetof(PipelineCacheFileHeader, m_dataSize) == 8);
static_assert(offsetof(PipelineCacheFileHeader, m_vendorId) == 24);
static_assert(offsetof(PipelineCacheFileHeader, m_pipelineCacheUuid) == 40);
static_assert(offsetof(PipelineCacheFileHeader, m_keyCount) == 56);
static_assert(offsetof(PipelineCacheFileHeader, m_keyVersion) == 64);
static_assert(std::is_trivially_copyable_v<PipelineCacheFileHeader> &&
              std::is_standard_layout_v<PipelineCacheFileHeader>);

} // namespace reality::rhi
