#pragma once

#include <filesystem>
#include <string>

namespace reality::editor
{

// A directory of sources, as one of those that are cooked together. See AssetCatalogScanner.
struct AssetSourceRoot
{
    std::filesystem::path m_directory{};
    std::string m_prefix{}; // Before the paths of its sources: empty, or a folder ended in '/'.
};

} // namespace reality::editor
