#pragma once

#include <RealityEditor/Assets/AssetListing.h>

#include <filesystem>
#include <functional>

namespace reality::editorui
{
class DialogManager;
}

namespace reality::editor
{

class AssetCatalog;

// "Open Scene": the scenes of the project to choose from, with a search, and the path by hand for one that is elsewhere.
//
// Ownership: the application. Everything given must outlive it, and it must outlive the DialogManager, which calls it.
// Threads: the Game Thread.
class SceneOpenDialog
{
public:
    SceneOpenDialog(AssetCatalog& catalog, editorui::DialogManager& dialogs,
                    std::function<void(const std::filesystem::path& file)> open);

    SceneOpenDialog(const SceneOpenDialog&) = delete;
    SceneOpenDialog& operator=(const SceneOpenDialog&) = delete;

    void Show(); // It also scans again.

private:
    void Draw();

    AssetCatalog& m_catalog;
    editorui::DialogManager& m_dialogs;
    std::function<void(const std::filesystem::path&)> m_open;
    AssetListing m_listing;
    AssetQuery m_query;
};

} // namespace reality::editor
