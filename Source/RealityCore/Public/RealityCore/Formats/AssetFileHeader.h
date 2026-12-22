#pragma once

#include <RealityCore/Serialization/BinaryScalar.h> // Asserts that the platform is little-endian.

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// First bytes of .rmesh, .rmat and .rmanifest files. All three are a container of sections:
//
//   AssetFileHeader
//   AssetSectionRecord[m_sectionCount]   right after the header
//   section data                         each one at a multiple of kSectionAlignment
//
// Little-endian, without pointers: offsets count from the start of the header. Sections follow the
// order of the table, separated only by the padding that aligns them, and the file ends with the
// last byte of the last one. Padding and reserved fields are zero, so that equal content gives equal
// bytes.
//
// The data is untrusted. docs/formats/README.md lists the checks of a reader, in order.
struct AssetFileHeader
{
    static constexpr std::uint64_t kSectionAlignment = 16;

    std::uint32_t m_magic = 0; // MeshFormat, MaterialFormat or ManifestFormat.
    std::uint16_t m_formatVersion = 0; // Of that format. Readers accept only the current one.
    std::uint16_t m_headerSize = 32;
    std::uint64_t m_fileSize = 0; // Whole file, this header included.
    std::uint64_t m_tableHash = 0; // Fnv1a64 of the section table, which has the hashes of the sections.
    std::uint32_t m_sectionCount = 0; // At least one.
    std::uint32_t m_reserved = 0;
};

static_assert(sizeof(AssetFileHeader) == 32);
static_assert(alignof(AssetFileHeader) == 8);
static_assert(offsetof(AssetFileHeader, m_formatVersion) == 4);
static_assert(offsetof(AssetFileHeader, m_headerSize) == 6);
static_assert(offsetof(AssetFileHeader, m_fileSize) == 8);
static_assert(offsetof(AssetFileHeader, m_tableHash) == 16);
static_assert(offsetof(AssetFileHeader, m_sectionCount) == 24);
static_assert(std::is_trivially_copyable_v<AssetFileHeader> && std::is_standard_layout_v<AssetFileHeader>);
static_assert(std::has_unique_object_representations_v<AssetFileHeader>); // No implicit padding.

} // namespace reality::core
