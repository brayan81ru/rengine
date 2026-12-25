#include <RealityEditor/Assets/AssetBrowserFileActions.h>

#include <RealityCore/Platform/Paths.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetContents.h>
#include <RealityEditor/Assets/AssetFileOperations.h>
#include <RealityEditor/Assets/AssetUsers.h>
#include <RealityEditorUI/Dialogs/DialogManager.h>
#include <RealityEditorUI/Toasts/ToastManager.h>

#include <algorithm>
#include <system_error>
#include <utility>

namespace reality::editor
{
namespace
{

constexpr std::size_t kShownUsers = 10;

std::string_view LastPart(std::string_view path) noexcept
{
    return path.substr(path.rfind('/') + 1);
}

std::string ParentPrefix(std::string_view path)
{
    return std::string(path.substr(0, path.rfind('/') + 1)); // npos + 1 is 0.
}

std::string Describe(const std::vector<std::string>& paths)
{
    return paths.size() == 1 ? "'" + std::string(LastPart(paths.front())) + "'"
                             : std::to_string(paths.size()) + " items";
}

std::string List(const std::vector<std::string>& lines)
{
    std::string text;
    for (std::size_t i = 0; i < std::min(lines.size(), kShownUsers); ++i)
    {
        text += "\n  " + lines[i];
    }
    if (lines.size() > kShownUsers)
    {
        text += "\n  and " + std::to_string(lines.size() - kShownUsers) + " more";
    }
    return text;
}

} // namespace

AssetBrowserFileActions::AssetBrowserFileActions(AssetCatalog& catalog, editorui::DialogManager& dialogs,
                                                 editorui::ToastManager& toasts, const AssetBrowserActions& actions,
                                                 Changed changed)
    : m_catalog(catalog)
    , m_dialogs(dialogs)
    , m_toasts(toasts)
    , m_actions(actions)
    , m_changed(std::move(changed))
{
}

bool AssetBrowserFileActions::CanChange(std::string_view path) const
{
    if (path.empty() || path == "Engine" || path.starts_with("Engine/"))
    {
        return false;
    }
    const AssetCatalogData& data = m_catalog.GetData();
    for (const AssetCatalogEntry& entry : data.m_entries)
    {
        if (entry.m_path == path)
        {
            return !entry.m_file.empty();
        }
    }
    for (const AssetSourceRoot& root : m_catalog.GetDesc().m_roots)
    {
        const auto relative = path.starts_with(root.m_prefix)
            ? core::Paths::FromUtf8(path.substr(root.m_prefix.size()))
            : std::nullopt;
        std::error_code error;
        if (relative && !relative->empty() && std::filesystem::is_directory(root.m_directory / *relative, error))
        {
            return true;
        }
    }
    return false;
}

std::vector<std::string> AssetBrowserFileActions::Changeable(const std::vector<std::string>& paths) const
{
    std::vector<std::string> kept;
    for (const std::string& path : paths)
    {
        const bool isInside = std::ranges::any_of(paths, [&path](const std::string& other) {
            return path.size() > other.size() && path.starts_with(other) && path[other.size()] == '/';
        });
        if (!isInside && CanChange(path))
        {
            kept.push_back(path);
        }
    }
    if (kept.empty() && !paths.empty())
    {
        Fail("Read only", "The content of the engine and what a source gives have no file of their own here.");
    }
    return kept;
}

void AssetBrowserFileActions::Fail(const std::string& title, const std::string& reason) const
{
    m_toasts.Show(editorui::MessageSeverity::Error, title, reason);
}

bool AssetBrowserFileActions::FindUsers(const std::vector<std::string>& paths, std::vector<std::string>& users) const
{
    const AssetCatalogData& data = m_catalog.GetData();
    std::vector<core::AssetId> ids;
    for (const AssetCatalogEntry* const entry : AssetContents::Find(data, paths))
    {
        ids.push_back(entry->m_id);
    }
    AssetUsers cooked;
    std::string error;
    const bool isRead = cooked.Read(m_catalog.GetDesc().m_cookedDirectory, error);
    for (const core::AssetId id : cooked.Find(ids))
    {
        const AssetCatalogEntry* const entry = data.Find(id);
        users.push_back(entry != nullptr ? entry->m_path : "an asset that is no longer in the project");
    }
    std::ranges::sort(users);
    if (m_actions.m_otherUsers)
    {
        for (std::string& other : m_actions.m_otherUsers(ids))
        {
            users.push_back(std::move(other));
        }
    }
    if (!isRead)
    {
        users.push_back("unknown: " + error);
    }
    return isRead;
}

void AssetBrowserFileActions::Run(std::vector<AssetPathChange> changes, std::function<std::string()> operation,
                                  std::string done)
{
    auto apply = [this, changes, operation = std::move(operation), done = std::move(done)] {
        m_catalog.Wait(); // A scan writes .rmeta files.
        const std::string error = operation();
        if (!error.empty())
        {
            Fail("The files were not changed", error);
            return false;
        }
        m_catalog.Refresh();
        m_catalog.Wait();
        m_toasts.Show(editorui::MessageSeverity::Success, done, "");
        m_changed(changes);
        return true;
    };
    if (m_actions.m_changeFiles)
    {
        m_actions.m_changeFiles(std::move(changes), std::move(apply));
    }
    else
    {
        static_cast<void>(apply());
    }
}

void AssetBrowserFileActions::AskRename(const std::string& path)
{
    if (Changeable({path}).empty())
    {
        return;
    }
    std::string name(LastPart(path));
    std::string extension;
    const bool isSource = std::ranges::any_of(m_catalog.GetData().m_entries, [&path](const AssetCatalogEntry& entry) {
        return entry.m_path == path;
    });
    if (const std::size_t dot = name.rfind('.'); isSource && dot != std::string::npos)
    {
        extension = name.substr(dot);
        name.resize(dot);
    }
    m_dialogs.ShowPrompt(
        {.title = isSource ? "Rename Asset" : "Rename Folder",
         .label = "New name for '" + std::string(LastPart(path)) + "'",
         .value = name,
         .confirmLabel = "Rename"},
        [this, path, extension, name](const std::string& value) {
            if (value == name)
            {
                return;
            }
            Run({{path, ParentPrefix(path) + value + extension}},
                [this, path, value] { return AssetFileOperations::Rename(m_catalog.GetDesc(), path, value); },
                "Renamed to " + value);
        });
}

void AssetBrowserFileActions::AskDelete(const std::vector<std::string>& paths)
{
    const std::vector<std::string> kept = Changeable(paths);
    if (kept.empty())
    {
        return;
    }
    if (m_actions.m_trashDirectory.empty())
    {
        Fail("Delete", "There is no trash folder.");
        return;
    }
    m_catalog.Wait();
    std::string message = "Delete " + Describe(kept) + "?";
    if (kept.size() > 1)
    {
        message += List(kept);
    }
    std::vector<std::string> users;
    static_cast<void>(FindUsers(kept, users));
    if (!users.empty())
    {
        message += "\n\nStill used by:" + List(users)
            + "\nThose references will be broken, and cooking will report them.";
    }
    message += "\n\nThe files move to " + core::Paths::ToUtf8(m_actions.m_trashDirectory).value_or("the trash folder")
        + ", with their .rmeta. There is no undo: take them back from there.";

    std::vector<AssetPathChange> changes;
    for (const std::string& path : kept)
    {
        changes.push_back({path, {}});
    }
    m_dialogs.ShowConfirm(
        {.title = "Delete", .message = std::move(message), .confirmLabel = "Delete", .isDestructive = true},
        [this, kept, changes] {
            Run(changes,
                [this, kept] {
                    return AssetFileOperations::Delete(m_catalog.GetDesc(), kept, m_actions.m_trashDirectory);
                },
                "Deleted " + Describe(kept));
        });
}

void AssetBrowserFileActions::Duplicate(const std::vector<std::string>& paths)
{
    const std::vector<std::string> kept = Changeable(paths);
    if (kept.empty())
    {
        return;
    }
    m_catalog.Wait();
    std::vector<AssetPathChange> added;
    for (const std::string& path : kept)
    {
        std::string copy;
        if (const std::string error = AssetFileOperations::Duplicate(m_catalog.GetDesc(), path, copy); !error.empty())
        {
            Fail("Duplicate failed", error);
            break;
        }
        added.push_back({{}, std::move(copy)});
    }
    if (added.empty())
    {
        return;
    }
    m_catalog.Refresh();
    m_catalog.Wait();
    m_toasts.Show(editorui::MessageSeverity::Success,
                  added.size() == 1 ? "Duplicated as " + std::string(LastPart(added.front().m_to))
                                    : "Duplicated " + std::to_string(added.size()) + " items",
                  "");
    m_changed(added);
}

void AssetBrowserFileActions::Move(const std::vector<std::string>& paths, const std::string& folder)
{
    std::vector<std::string> kept = Changeable(paths);
    std::erase_if(kept, [&folder](const std::string& path) {
        return ParentPrefix(path) == (folder.empty() ? folder : folder + "/") || path == folder;
    });
    if (kept.empty())
    {
        return;
    }
    std::vector<AssetPathChange> changes;
    for (const std::string& path : kept)
    {
        changes.push_back({path, folder + (folder.empty() ? "" : "/") + std::string(LastPart(path))});
    }
    Run(std::move(changes),
        [this, kept, folder] { return AssetFileOperations::Move(m_catalog.GetDesc(), kept, folder); },
        "Moved " + Describe(kept) + " to " + (folder.empty() ? "Assets" : folder));
}

void AssetBrowserFileActions::ShowUsers(const std::string& path)
{
    m_catalog.Wait();
    std::vector<std::string> users;
    static_cast<void>(FindUsers({path}, users));
    const std::string name(LastPart(path));
    m_dialogs.ShowMessage("Users of " + name,
                          users.empty() ? "No cooked asset uses '" + name + "'."
                                        : "'" + name + "' is used by:" + List(users));
}

} // namespace reality::editor
