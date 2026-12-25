#pragma once

#include <RealityEditor/Assets/AssetBrowserActions.h>

#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reality::editorui
{
class DialogManager;
class ToastManager;
}

namespace reality::editor
{

class AssetCatalog;

// The file operations of the content browser: their questions, AssetFileOperations and what the user is told.
//
// Ownership: AssetBrowserPanel. Everything given must outlive it, and it the dialogs that it asks for.
// Threads: the Game Thread.
class AssetBrowserFileActions
{
public:
    // changed: after files have been changed and the catalog read again. added: the copies, with m_from empty.
    using Changed = std::function<void(std::span<const AssetPathChange> changes)>;

    AssetBrowserFileActions(AssetCatalog& catalog, editorui::DialogManager& dialogs, editorui::ToastManager& toasts,
                            const AssetBrowserActions& actions, Changed changed);

    AssetBrowserFileActions(const AssetBrowserFileActions&) = delete;
    AssetBrowserFileActions& operator=(const AssetBrowserFileActions&) = delete;

    // Whether it is a source or a folder of the project: not of the engine, nor inside of another source.
    bool CanChange(std::string_view path) const;

    void AskRename(const std::string& path);
    void AskDelete(const std::vector<std::string>& paths); // Says who uses them.
    void Duplicate(const std::vector<std::string>& paths);
    void Move(const std::vector<std::string>& paths, const std::string& folder);
    void ShowUsers(const std::string& path);

private:
    // Those of paths that can change. Tells the user if there is none.
    std::vector<std::string> Changeable(const std::vector<std::string>& paths) const;
    // Lines with the names of those that use what goes with the paths. false, with the reason as the line, if unknown.
    bool FindUsers(const std::vector<std::string>& paths, std::vector<std::string>& users) const;
    void Run(std::vector<AssetPathChange> changes, std::function<std::string()> operation, std::string done);
    void Fail(const std::string& title, const std::string& reason) const;

    AssetCatalog& m_catalog;
    editorui::DialogManager& m_dialogs;
    editorui::ToastManager& m_toasts;
    const AssetBrowserActions& m_actions;
    Changed m_changed;
};

} // namespace reality::editor
