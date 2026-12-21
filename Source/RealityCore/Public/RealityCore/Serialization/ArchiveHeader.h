#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// First bytes of an archive: one reflected object together with the schema it was written with.
//
//   ArchiveHeader
//   ArchiveTypeRecord[m_typeCount]           at m_schemaOffset, sorted by m_typeId
//   ArchivePropertyRecord[m_propertyCount]   right after the types
//   object data                              at m_dataOffset, m_dataSize bytes, up to the end
//
// Little-endian. Offsets count from the start of the header, and sections start at multiples of 8.
// Sections are contiguous, type ids are strictly increasing, and the property ranges of the structs
// follow one another in that order. A reader rejects anything else.
//
// The schema holds every type reachable from the root, scalars included, so that a reader can skip
// data of types and properties that no longer exist.
//
// The object data has no padding nor tags. By TypeKind:
//   Bool     one byte, 0 or 1
//   Int*, UInt*, Float, Double   their own size
//   Enum     as its underlying integer
//   String   std::uint64_t length in bytes, then UTF-8 without terminator
//   Vector   its scalars
//   Array    std::uint64_t count, then the elements; each must take at least one byte
//   Struct   its properties, in the order of the schema
struct ArchiveHeader
{
    static constexpr std::uint32_t kMagic = 0x43524152; // "RARC"
    static constexpr std::uint16_t kFormatVersion = 1; // Of this layout, not of the types.
    // Nested structs and arrays of a value. It bounds the recursion of the reader, and is not part
    // of the layout: it may be raised without a new kFormatVersion, but never lowered. Store deep
    // hierarchies, such as scenes and graphs, as flat arrays with indices.
    static constexpr std::uint32_t kMaxDepth = 128;

    std::uint32_t m_magic = kMagic;
    std::uint16_t m_formatVersion = kFormatVersion;
    std::uint16_t m_headerSize = 64;
    std::uint64_t m_fileSize = 0; // Whole archive, this header included.
    std::uint64_t m_contentHash = 0; // Fnv1a64 of everything after the header.
    std::uint64_t m_rootTypeId = 0;
    std::uint64_t m_schemaOffset = 0;
    std::uint32_t m_typeCount = 0;
    std::uint32_t m_propertyCount = 0;
    std::uint64_t m_dataOffset = 0;
    std::uint64_t m_dataSize = 0;
};

static_assert(sizeof(ArchiveHeader) == 64);
static_assert(alignof(ArchiveHeader) == 8);
static_assert(offsetof(ArchiveHeader, m_fileSize) == 8);
static_assert(offsetof(ArchiveHeader, m_typeCount) == 40);
static_assert(offsetof(ArchiveHeader, m_dataOffset) == 48);
static_assert(std::is_trivially_copyable_v<ArchiveHeader> && std::is_standard_layout_v<ArchiveHeader>);

} // namespace reality::core
