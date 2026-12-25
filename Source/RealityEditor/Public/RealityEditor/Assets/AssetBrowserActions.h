#pragma once

#include <RealityEditor/Assets/AssetCatalogEntry.h>
#include <RealityEditor/Assets/AssetPathChange.h>

#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <vector>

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

    // Around a move, a rename or a delete: the application asks about what is not saved, and then or later, but outside of
    // the draw of the browser, calls apply, which changes the files and reads the catalog again. false: nothing changed.
    // Empty: apply is called at once.
    std::function<void(std::vector<AssetPathChange> changes, std::function<bool()> apply)> m_changeFiles{};
    // Who uses them that the cooked files do not say, such as the open scene, as the user would call it.
    std::function<std::vector<std::string>(std::span<const core::AssetId> assets)> m_otherUsers{};
    std::filesystem::path m_trashDirectory{}; // Where Delete leaves the files. Empty: nothing is deleted.
};

} // namespace reality::editor
