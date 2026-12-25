// EditorApplication: what moving, renaming and deleting sources means for the open scene, the documents and the cook.
#include "EditorApplication.h"

#include "SplashScreen.h"

#include <RealityCore/Assets/SceneFileView.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityEditor/Application/EditorShell.h>
#include <RealityEditor/Assets/AssetBrowserPanel.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetContents.h>
#include <RealityEditor/Assets/AssetInspector.h>
#include <RealityEditor/Deploy/GameExport.h>
#include <RealityEditor/Documents/AssetDocumentHost.h>
#include <RealityEditor/Documents/IAssetDocument.h>
#include <RealityEditor/Documents/SceneDocument.h>
#include <RealityEditor/Import/CookQueue.h>
#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEngine/Project/ProjectSettings.h>

#include <imgui.h>

#include <algorithm>
#include <system_error>
#include <utility>

namespace reality::editorapp
{

namespace fs = std::filesystem;

void EditorApplication::AddAssetCommands()
{
    editorui::CommandRegistry& commands = m_shell->GetCommands();
    const auto add = [&commands](const char* id, const char* label, ImGuiKeyChord shortcut,
                                 std::function<void()> execute) {
        commands.Add({.id = id, .label = label, .shortcut = shortcut, .panel = "assets",
                      .execute = std::move(execute)});
    };
    add("assets.rename", "Rename Asset", ImGuiKey_F2, [this] { m_assetBrowser->RequestRename(); });
    add("assets.duplicate", "Duplicate Asset", ImGuiMod_Ctrl | ImGuiKey_D,
        [this] { m_assetBrowser->RequestDuplicate(); });
    add("assets.delete", "Delete Asset", ImGuiKey_Delete, [this] { m_assetBrowser->RequestDelete(); });
}

std::vector<std::string> EditorApplication::FindOpenUsers(std::span<const core::AssetId> assets)
{
    std::vector<std::string> users;
    const auto isOne = [&assets](core::AssetId id) { return std::ranges::find(assets, id) != assets.end(); };
    // What the open scene uses, also if it is not saved.
    std::string error;
    if (const auto bytes = m_document ? m_document->Serialize(error) : std::nullopt)
    {
        core::SceneView view;
        if (core::SceneView::Open(*bytes, view) == core::AssetReadResult::Success
            && std::ranges::any_of(view.GetDependencies(), isOne))
        {
            users.push_back("the open scene (" + m_scene->GetName() + ")");
        }
    }
    const std::string startup = engine::ProjectSettings::GetStartupScene();
    if (!startup.empty() && isOne(core::AssetId::FromPath(startup)))
    {
        users.push_back("the startup scene of the project (Project settings)");
    }
    return users;
}

void EditorApplication::ChangeFiles(std::vector<editor::AssetPathChange> changes, std::function<bool()> apply)
{
    if (m_project->IsReadOnly())
    {
        m_shell->GetToasts().Show(editorui::MessageSeverity::Error, "The files were not changed",
                                  "The project is open read only.");
        return;
    }
    std::vector<std::string> paths;
    for (const editor::AssetPathChange& change : changes)
    {
        paths.push_back(change.m_from);
    }
    std::vector<editor::ISettingsEditor*> editors;
    for (const editor::AssetCatalogEntry* const entry :
         editor::AssetContents::Find(m_assetCatalog->GetData(), paths))
    {
        for (const auto& document : m_documents->GetDocuments())
        {
            if (document->GetAsset() == entry->m_id)
            {
                editors.push_back(document.get());
            }
        }
    }
    if (m_assetInspector)
    {
        editors.push_back(m_assetInspector.get());
    }
    ConfirmEditors(std::move(editors),
                   [this, changes = std::move(changes), apply = std::move(apply)] {
                       m_fileChanges = changes;
                       m_applyFileChange = apply;
                       if (m_cook && m_cook->IsBusy())
                       {
                           m_shell->GetToasts().Show(editorui::MessageSeverity::Info, "Waiting for the cooker",
                                                     "The files change when it finishes.");
                       }
                   },
                   0);
}

void EditorApplication::UpdateFileChange()
{
    // The sources must not change while they are cooked or exported.
    if (m_applyFileChange && !(m_cook && m_cook->IsBusy()) && !(m_export && m_export->IsBusy()))
    {
        ApplyFileChange();
    }
}

void EditorApplication::ApplyFileChange()
{
    const std::function<bool()> apply = std::exchange(m_applyFileChange, nullptr);
    const std::vector<editor::AssetPathChange> changes = std::exchange(m_fileChanges, {});
    std::vector<std::string> paths;
    for (const editor::AssetPathChange& change : changes)
    {
        paths.push_back(change.m_from);
    }

    // The documents keep the path of their source: closed now, and opened again with the same id.
    std::vector<core::AssetId> open;
    const core::AssetId active =
        m_documents->GetActive() != nullptr ? m_documents->GetActive()->GetAsset() : core::AssetId{};
    for (const editor::AssetCatalogEntry* const entry :
         editor::AssetContents::Find(m_assetCatalog->GetData(), paths))
    {
        const auto& documents = m_documents->GetDocuments();
        if (std::ranges::any_of(documents, [entry](const auto& document) { return document->GetAsset() == entry->m_id; }))
        {
            open.push_back(entry->m_id);
        }
    }

    // Where the file of the open scene goes, if it is one of them.
    const fs::path assets = m_project->GetLayout().GetAssetDirectory();
    std::optional<fs::path> scene;
    if (!m_scene->GetFile().empty())
    {
        std::error_code error;
        const std::string file = core::Paths::ToUtf8(m_scene->GetFile().lexically_relative(
                                                         fs::absolute(assets, error).lexically_normal()))
                                     .value_or(std::string());
        for (const editor::AssetPathChange& change : changes)
        {
            if (file != change.m_from && !file.starts_with(change.m_from + "/"))
            {
                continue;
            }
            const auto target = core::Paths::FromUtf8(change.m_to + file.substr(change.m_from.size()));
            scene = change.m_to.empty() || !target ? fs::path() : assets / *target;
        }
    }

    for (const core::AssetId asset : open)
    {
        m_documents->CloseWithoutAsking(asset);
    }
    const bool isChanged = apply();
    if (isChanged && scene)
    {
        m_scene->SetFile(*scene);
        if (scene->empty())
        {
            m_shell->GetToasts().Show(editorui::MessageSeverity::Warning, "The open scene was deleted",
                                      "It is still open: save it to keep it.");
        }
    }
    for (const core::AssetId asset : open)
    {
        const editor::AssetCatalogEntry* const entry = m_assetCatalog->Find(asset);
        // A deleted one stays in the catalog, without a file, until the next cook.
        if (entry != nullptr && (!isChanged || !entry->m_file.empty()))
        {
            static_cast<void>(m_documents->Open(*entry));
        }
    }
    const editor::AssetCatalogEntry* const shown = m_assetCatalog->Find(active);
    if (shown != nullptr && (!isChanged || !shown->m_file.empty()))
    {
        static_cast<void>(m_documents->Open(*shown));
    }
    else if (active == core::AssetId{})
    {
        m_documents->ShowScene();
    }
    const bool isDeleted = std::ranges::any_of(changes, [](const auto& change) { return change.m_to.empty(); });
    if (isChanged && isDeleted && m_cook)
    {
        m_cook->Cook(); // So that what was deleted leaves the cooked assets.
    }
}

void EditorApplication::RunAssetAction()
{
    if (m_hasRunAssetAction || m_options.assetAction.empty() || !m_hasSelectedAssets || !m_assetBrowser
        || m_assetCatalog->IsScanning() || (m_cook && m_cook->IsBusy()) || m_splash->IsActive())
    {
        return;
    }
    m_hasRunAssetAction = true;
    m_readyFrames = 0;
    if (m_options.assetAction == "menu")
    {
        m_assetBrowser->ShowMenu();
    }
    else if (m_options.assetAction == "rename")
    {
        m_assetBrowser->RequestRename();
    }
    else if (m_options.assetAction == "delete")
    {
        m_assetBrowser->RequestDelete();
    }
    else if (m_options.assetAction == "users")
    {
        m_assetBrowser->RequestUsers();
    }
}

} // namespace reality::editorapp
