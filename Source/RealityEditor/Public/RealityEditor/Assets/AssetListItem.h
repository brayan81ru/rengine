#pragma once

#include <cstdint>

namespace reality::editor
{

// A position of AssetCatalogData::m_folders or m_entries.
struct AssetListItem
{
    std::uint32_t m_index = 0;
    bool m_isFolder = false;
};

} // namespace reality::editor
