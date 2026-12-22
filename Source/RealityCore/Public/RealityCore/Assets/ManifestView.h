#pragma once

#include <RealityCore/Assets/AssetStrings.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/AssetReadResult.h>
#include <RealityCore/Formats/ManifestEntry.h>

#include <cstddef>
#include <span>
#include <string_view>

namespace reality::core
{

// Reads an asset manifest in place. See ManifestFormat. It is not an AssetView: the manifest has no id.
//
// Ownership: none; the file must outlive it and everything it returns. It never allocates.
// Threads: immutable once open.
class ManifestView
{
public:
    ManifestView() noexcept = default; // Without entries.

    // All the checks of docs/formats/README.md and ManifestEntry. Among them, that every path passes
    // AssetPath::IsValid and gives the id of its entry. Two paths that differ only in case are not looked
    // for: the cooker refuses them, and here the worst outcome is loading the other file, which is also checked.
    //
    // file: aligned to AssetFileHeader::kSectionAlignment (asserted), as AssetBuffer is.
    [[nodiscard]] static AssetReadResult Open(std::span<const std::byte> file, ManifestView& view) noexcept;

    // Sorted by id.
    std::span<const ManifestEntry> GetEntries() const noexcept { return m_entries; }

    // By binary search. nullptr if there is no such asset.
    const ManifestEntry* Find(AssetId id) const noexcept;

    // entry: of this manifest.
    std::string_view GetPath(const ManifestEntry& entry) const noexcept { return m_strings.Get(entry.m_path); }
    std::span<const AssetId> GetDependencies(const ManifestEntry& entry) const noexcept
    {
        return m_dependencies.subspan(entry.m_firstDependency, entry.m_dependencyCount);
    }

private:
    std::span<const ManifestEntry> m_entries;
    std::span<const AssetId> m_dependencies; // Of all the entries.
    AssetStrings m_strings;
};

} // namespace reality::core
