#pragma once

#include <RealityCore/Serialization/BinaryScalar.h> // Asserts that the platform is little-endian.

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::editor
{

// First bytes of a .rthumb, the file of a thumbnail in Library/Editor/Thumbnails. Its pixels follow at m_pixelOffset, those of
// ThumbnailImage. Not compressed: 256 KiB with the default size, and there is no decoder in the engine.
//
// Little-endian. A cache of the machine: neither distributed nor kept between versions. The data is untrusted: a file with any
// other value than the expected one counts as absent and is written again.
struct ThumbnailFileHeader
{
    static constexpr std::uint32_t kMagic = 0x4D485452u; // "RTHM".
    static constexpr std::uint16_t kFormatVersion = 1;

    std::uint32_t m_magic = kMagic;
    std::uint16_t m_formatVersion = kFormatVersion;
    std::uint16_t m_headerSize = 56;
    std::uint64_t m_fileSize = 0; // Whole file: m_pixelOffset + m_pixelSize.
    std::uint64_t m_key = 0; // ThumbnailKey::m_value, also in the name of the file.
    std::uint64_t m_pixelOffset = 56; // From the start of the file.
    std::uint64_t m_pixelSize = 0; // m_width * m_height * 4.
    std::uint64_t m_pixelHash = 0; // Fnv1a64 of the pixels: a write that was cut short is not shown.
    std::uint32_t m_width = 0; // From 1 to ThumbnailImage::kMaxSide.
    std::uint32_t m_height = 0;
};

static_assert(sizeof(ThumbnailFileHeader) == 56);
static_assert(alignof(ThumbnailFileHeader) == 8);
static_assert(offsetof(ThumbnailFileHeader, m_formatVersion) == 4);
static_assert(offsetof(ThumbnailFileHeader, m_headerSize) == 6);
static_assert(offsetof(ThumbnailFileHeader, m_fileSize) == 8);
static_assert(offsetof(ThumbnailFileHeader, m_key) == 16);
static_assert(offsetof(ThumbnailFileHeader, m_pixelOffset) == 24);
static_assert(offsetof(ThumbnailFileHeader, m_pixelSize) == 32);
static_assert(offsetof(ThumbnailFileHeader, m_pixelHash) == 40);
static_assert(offsetof(ThumbnailFileHeader, m_width) == 48);
static_assert(std::is_trivially_copyable_v<ThumbnailFileHeader> && std::is_standard_layout_v<ThumbnailFileHeader>);
static_assert(std::has_unique_object_representations_v<ThumbnailFileHeader>); // No implicit padding.

} // namespace reality::editor
