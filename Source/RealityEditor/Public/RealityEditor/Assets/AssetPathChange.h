#pragma once

#include <string>

namespace reality::editor
{

// A source or a folder that is moved, renamed or deleted, with paths as those of AssetCatalogEntry::m_path.
struct AssetPathChange
{
    std::string m_from{};
    std::string m_to{}; // Empty: it is deleted.
};

} // namespace reality::editor
