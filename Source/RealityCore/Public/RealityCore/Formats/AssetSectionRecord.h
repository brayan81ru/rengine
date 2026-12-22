#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// A section of an asset file. See AssetFileHeader.
//
// The table is strictly increasing by (m_type, m_index), so a pair appears at most once. A section is
// an array of m_size / m_stride elements. It is never empty: an array without elements has no section.
//
// Extending a format:
// - New data goes into a new section type. Files without it stay valid, so the version does not change.
// - A reader skips the types it does not know, unless they have kFlagRequired.
// - Changing the meaning or the layout of an existing section needs a new version of the format.
struct AssetSectionRecord
{
    // The file cannot be used correctly without this section: reject it if the type is unknown.
    static constexpr std::uint32_t kFlagRequired = 1u << 0;
    static constexpr std::uint32_t kKnownFlags = kFlagRequired; // Reject files with any other.

    std::uint32_t m_type = 0; // MeshSection, MaterialSection or ManifestSection. Never zero.
    std::uint32_t m_index = 0; // Tells apart sections of one type: the LOD in a mesh, else zero.
    std::uint64_t m_offset = 0; // Multiple of AssetFileHeader::kSectionAlignment.
    std::uint64_t m_size = 0; // Bytes, without the padding. A multiple of m_stride.
    std::uint64_t m_hash = 0; // Fnv1a64 of its bytes. It allows reading one LOD on its own.
    std::uint32_t m_stride = 0; // Bytes per element: exactly the size of its type.
    std::uint32_t m_flags = 0;
};

static_assert(sizeof(AssetSectionRecord) == 40);
static_assert(alignof(AssetSectionRecord) == 8);
static_assert(offsetof(AssetSectionRecord, m_offset) == 8);
static_assert(offsetof(AssetSectionRecord, m_size) == 16);
static_assert(offsetof(AssetSectionRecord, m_hash) == 24);
static_assert(offsetof(AssetSectionRecord, m_stride) == 32);
static_assert(std::is_trivially_copyable_v<AssetSectionRecord> && std::is_standard_layout_v<AssetSectionRecord>);
static_assert(std::has_unique_object_representations_v<AssetSectionRecord>);

} // namespace reality::core
