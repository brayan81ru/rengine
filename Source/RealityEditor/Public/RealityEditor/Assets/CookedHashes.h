#pragma once

#include <cstdint>
#include <unordered_map>

namespace reality::core
{
class ManifestView;
}

namespace reality::editor
{

// What each cooked asset looks like, as a number: of its content (ManifestEntry::m_contentHash) and of that of all its
// dependencies, direct or not. It changes when a texture of a material of a mesh is cooked again with another result, and not
// when a source is saved without changes.
//
// Stateless. Threads: any; AssetCatalogScanner calls it in its worker and leaves the result in AssetCatalogEntry::m_cookedHash.
class CookedHashes
{
public:
    CookedHashes() = delete;

    // By AssetId::m_value; never 0. The order of the entries and of the dependencies does not matter. A dependency that is not
    // in the manifest counts by its id, and a cycle, which the cooker never writes, ends.
    static std::unordered_map<std::uint64_t, std::uint64_t> Compute(const core::ManifestView& manifest);
};

} // namespace reality::editor
