#pragma once

#include <RealityEditor/Assets/AssetCatalogEntry.h>

#include <functional>

namespace reality::editor
{

// What the browser asks the application to do with an asset. An empty one is not offered.
struct AssetBrowserActions
{
    std::function<void(const AssetCatalogEntry& entry)> m_addToScene{}; // Of a mesh.
    std::function<void(const AssetCatalogEntry& entry)> m_openScene{}; // Of a scene with a file.
    std::function<void(const AssetCatalogEntry& entry)> m_openAsset{}; // Its document, on a double click.
    std::function<bool(core::AssetType type)> m_canOpenAsset{}; // Whether m_openAsset has one for that type.
    std::function<void()> m_import{}; // Asks for files of the disk, for the folder that is shown.
};

} // namespace reality::editor
