#pragma once

#include <RealityEditor/Assets/AssetCatalogEntry.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace reality::editor
{

// What one scan found. It does not change afterwards.
struct AssetCatalogData
{
    std::vector<AssetCatalogEntry> m_entries{};
    std::vector<std::string> m_folders{}; // Every one but the root, sorted.
    std::unordered_map<std::uint64_t, std::size_t> m_byId{}; // Positions in m_entries.
    std::vector<std::string> m_warnings{};

    // nullptr if there is no such asset.
    const AssetCatalogEntry* Find(core::AssetId id) const noexcept
    {
        const auto found = m_byId.find(id.m_value);
        return found == m_byId.end() ? nullptr : &m_entries[found->second];
    }
};

} // namespace reality::editor
