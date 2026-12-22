#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/AssetType.h>
#include <RealityCore/Formats/FileString.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// A cooked asset. See ManifestSection::Entries.
struct ManifestEntry
{
    AssetId m_id; // AssetId::FromPath(m_path). Not zero.
    std::uint64_t m_fileSize = 0; // Bytes. Not zero.
    std::uint64_t m_contentHash = 0; // Fnv1a64 of the whole file. The only integrity check of a .dds.
    FileString m_path; // Logical path. Untrusted: check its rules before opening a file with it.
    AssetType m_type = AssetType::Unknown; // Unknown values are valid: assets that this build cannot load.
    // Range in the Dependencies section: the assets that this one refers to directly. Strictly
    // increasing, without itself, and all of them in the manifest. The ranges of the entries follow
    // one another, in their order, and cover the section.
    std::uint32_t m_firstDependency = 0;
    std::uint32_t m_dependencyCount = 0;
    std::uint32_t m_reserved = 0;
};

static_assert(sizeof(ManifestEntry) == 48);
static_assert(alignof(ManifestEntry) == 8);
static_assert(offsetof(ManifestEntry, m_fileSize) == 8);
static_assert(offsetof(ManifestEntry, m_contentHash) == 16);
static_assert(offsetof(ManifestEntry, m_path) == 24);
static_assert(offsetof(ManifestEntry, m_type) == 32);
static_assert(offsetof(ManifestEntry, m_firstDependency) == 36);
static_assert(offsetof(ManifestEntry, m_dependencyCount) == 40);
static_assert(std::is_trivially_copyable_v<ManifestEntry> && std::is_standard_layout_v<ManifestEntry>);
static_assert(std::has_unique_object_representations_v<ManifestEntry>);

} // namespace reality::core
