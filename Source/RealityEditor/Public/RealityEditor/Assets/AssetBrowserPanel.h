#pragma once

#include <RealityEditor/Assets/AssetBrowserActions.h>
#include <RealityEditor/Assets/AssetBrowserFileActions.h>
#include <RealityEditor/Assets/AssetListing.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reality::editorui
{
class DialogManager;
class ToastManager;
}

namespace reality::editor
{

class AssetCatalog;
class AssetThumbnails;

// The content browser, with the layout of that of the previous editor of the author (C) Brayan Rivas: a toolbar with
// create, refresh, views and the breadcrumbs; the tree of folders; search, filters by type and the assets as cards or as
// a list; and a footer. Only what is visible is drawn, and nothing is computed again while nothing changes.
//
// Assets are dragged from it (AssetDragPayload). Dropped on a folder, they and the selected folders are moved there.
// Renaming, duplicating, deleting and "Show Users" are in the menu of each item (AssetBrowserFileActions).
//
// CVars: sys.Editor.Assets.Folder, .IsGrid, .TileSize, .FolderWidth, .SortByType and .SortDescending.
//
// Ownership: the application, which adds it to PanelHost as "assets". Everything given must outlive it.
// Threads: the Game Thread.
class AssetBrowserPanel
{
public:
    AssetBrowserPanel(AssetCatalog& catalog, editorui::DialogManager& dialogs, editorui::ToastManager& toasts,
                      AssetBrowserActions actions, AssetThumbnails* thumbnails = nullptr); // Null: icons.

    AssetBrowserPanel(const AssetBrowserPanel&) = delete;
    AssetBrowserPanel& operator=(const AssetBrowserPanel&) = delete;

    // The content of its window.
    void Draw();

    // The folder that it shows: empty, the root.
    const std::string& GetFolder() const noexcept { return m_query.m_folder; }

    // The paths of the selected assets and folders, in order of bytes. Ctrl adds or removes one, Shift takes a range.
    std::span<const std::string> GetSelection() const noexcept { return m_selection; }
    std::uint64_t GetSelectionRevision() const noexcept { return m_selectionRevision; } // Also with a click on the same.
    // And shows the folder of the first one, without a type filter, scrolled to it.
    void Select(std::vector<std::string> paths);
    // The last one clicked, or the first of Select, while it is selected. Empty: none.
    std::string_view GetPrimarySelection() const noexcept;

    // Of the selection, for the shortcuts of the application. Rename and users: only of one.
    void RequestRename();
    void RequestDuplicate();
    void RequestDelete();
    void RequestUsers();
    void ShowMenu(); // The one of the last clicked item, in the next draw.

private:
    void DrawToolbar();
    void DrawCreateMenu();
    void DrawFolders();
    void DrawFolderNode(std::size_t folder);
    void DrawFilters();
    void DrawGrid(const std::vector<AssetListItem>& items);
    void DrawList(const std::vector<AssetListItem>& items);
    // After the button or row of an item: selection, double click, drag, menu and tooltip.
    void HandleItem(const std::vector<AssetListItem>& items, std::size_t index, bool isPressed);
    const std::string& PathOf(const AssetListItem& item) const;
    void Click(const std::vector<AssetListItem>& items, std::size_t index);
    bool IsSelected(const std::string& path) const;
    void Enter(std::string_view folder);
    bool CanOpenAsset(const AssetCatalogEntry& entry) const;
    void Activate(const AssetCatalogEntry& entry);
    void Ask(const char* title, const char* initial, std::string parent);
    void Sync(); // The tree and the breadcrumbs, after a new scan or another folder.
    void DrawFileMenu(const std::string& path); // The entries of the menu of an item that change files.
    void DragFolder(const std::string& path); // After the item of a folder.
    void DropOnFolder(const std::string& folder); // After the item of a folder, or of the root.
    void Follow(std::span<const AssetPathChange> changes); // The folder shown and the selection.

    AssetCatalog& m_catalog;
    AssetThumbnails* m_thumbnails;
    editorui::DialogManager& m_dialogs;
    editorui::ToastManager& m_toasts;
    AssetBrowserActions m_actions;
    AssetBrowserFileActions m_files; // After m_actions, which it uses.
    std::vector<std::string> m_dragged{};
    std::function<void()> m_pending{}; // A change asked for while drawing, done after it.
    bool m_isMenuWanted = false;
    bool m_isRevealPending = false; // Scroll to m_selected.
    AssetListing m_listing;
    AssetQuery m_query;
    std::string m_selected; // Path of an asset or a folder, the last one clicked.
    std::vector<std::string> m_selection; // In order of bytes.
    std::uint64_t m_selectionRevision = 0;
    std::vector<std::vector<std::size_t>> m_children; // By folder; the last one, those of the root.
    std::vector<std::pair<std::string, std::string>> m_crumbs; // Label and folder.
    std::vector<std::string> m_history{std::string()};
    std::size_t m_historyIndex = 0;
    std::uint64_t m_generation = ~std::uint64_t{0};
    std::string m_syncedFolder;
};

} // namespace reality::editor
