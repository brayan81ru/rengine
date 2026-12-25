#pragma once

#include <RealityEditor/Assets/AssetSourceRoot.h>

#include <filesystem>
#include <vector>

namespace reality::editor
{

// Where an AssetCatalog looks. Everything is optional: without roots, only the manifest.
struct AssetCatalogDesc
{
    std::vector<AssetSourceRoot> m_roots{}; // The first one without prefix receives the new assets.
    std::filesystem::path m_cookedDirectory{}; // With the manifest.
    std::filesystem::path m_indexFile{}; // The one of the --index of the cooker.
    std::filesystem::path m_policyFile{}; // Assets.rcook. Empty: the one of the root of the sources.
};

} // namespace reality::editor
