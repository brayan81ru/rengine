// EditorApplication: what joins the queue of the cooker with the window, the scene and the content browser.
#include "EditorApplication.h"

#include "EditorLog.h"
#include "EditorPaths.h"

#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformFileDialog.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Application/EditorShell.h>
#include <RealityEditor/Assets/AssetBrowserPanel.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetInspector.h>
#include <RealityEditor/Assets/CookPolicyReader.h>
#include <RealityEditor/Import/CookQueue.h>
#include <RealityEditor/Import/CookWorkspace.h>
#include <RealityEditor/Import/ImportPlanner.h>
#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEditor/Viewport/SceneViewport.h>

#include <imgui.h>

#include <algorithm>
#include <string_view>
#include <utility>

namespace reality::editorapp
{
namespace
{

core::CVar<std::string> CVarCookProfile("sys.Editor.Cook.Profile", "",
                                        "Deployment profile that the editor cooks for. Empty: its own platform.");
core::CVar<std::int32_t> CVarCookTimeout("sys.Editor.Cook.TimeoutSeconds", 1800,
                                         "Longest run of the cooker before it is stopped.");
core::CVar<std::int32_t> CVarImportMaxSize("sys.Editor.Import.MaxFileSizeMB", 1024,
                                           "Largest file that can be imported.");
core::CVar<float> CVarAddDistance("sys.Editor.Assets.AddDistance", 5.0f,
                                  "Meters in front of the camera where --add puts a mesh.");

constexpr std::size_t kShownErrors = 8;

} // namespace

void EditorApplication::CreateImportTools(const EditorPaths& paths, const editor::AssetCatalogDesc& desc)
{
    if (editor::CookWorkspace::CookedRoots(desc.m_roots).empty())
    {
        return;
    }
    editor::CookQueueDesc queue;
    queue.m_cooker = paths.GetRoot() / REALITY_EDITOR_COOKER;
    queue.m_workDirectory = paths.GetRoot() / "EditorCook";
    queue.m_roots = desc.m_roots;
    queue.m_platform = REALITY_EDITOR_PLATFORM;
    queue.m_timeout = std::chrono::seconds(std::max(CVarCookTimeout.Get(), 1));
    queue.m_maxImportBytes = static_cast<std::uintmax_t>(std::max(CVarImportMaxSize.Get(), 1)) * 1024u * 1024u;
    m_cook = std::make_unique<editor::CookQueue>(std::move(queue), CVarCookProfile.Get());

    core::TypeRegistry types;
    assetmeta::AssetMetaTypes::Register(types);
    types.Freeze();
    std::vector<std::string> errors;
    if (const auto policy = editor::CookPolicyReader::Read(desc, types, errors))
    {
        for (const assetmeta::CookProfile& profile : policy->m_profiles)
        {
            m_profiles.push_back(profile.m_name);
        }
    }

    editorui::CommandRegistry& commands = m_shell->GetCommands();
    commands.Add({.id = "asset.import",
                  .label = "Import Asset...",
                  .icon = editorui::Icon::Package,
                  .execute = [this] { m_pendingDialog = [this] { ImportWithDialog(false); }; }});
    commands.Add({.id = "asset.importFolder",
                  .label = "Import Folder...",
                  .icon = editorui::Icon::Folder,
                  .execute = [this] { m_pendingDialog = [this] { ImportWithDialog(true); }; }});
}

void EditorApplication::ImportWithDialog(bool isFolder)
{
    const char* const title = isFolder ? "Import Folder" : "Import Assets";
    auto chosen = isFolder ? core::PlatformFileDialog::OpenFolders(title)
                           : core::PlatformFileDialog::OpenFiles(title, editor::ImportPlanner::GetPatterns());
    if (chosen)
    {
        Import(std::move(*chosen));
        return;
    }
    // Without a dialog of the system, the path is written.
    m_shell->GetDialogs().ShowPrompt({.title = title, .label = "Path on disk"}, [this](const std::string& path) {
        if (auto file = core::Paths::FromUtf8(path))
        {
            Import({std::move(*file)});
        }
    });
}

void EditorApplication::Import(std::vector<std::filesystem::path> files)
{
    if (files.empty())
    {
        return;
    }
    if (!m_cook)
    {
        m_shell->GetToasts().Show(editorui::MessageSeverity::Error, "Import",
                                  "This project has no source folders, or the editor only reads cooked assets.");
        return;
    }
    // Into the folder that the browser shows, if it is of the folder that receives the new assets.
    std::string folder = m_assetBrowser->GetFolder();
    for (const editor::AssetSourceRoot& root : m_cook->GetDesc().m_roots)
    {
        if (!root.m_prefix.empty() && (folder + "/").starts_with(root.m_prefix))
        {
            folder.clear();
        }
    }
    m_cook->Import(std::move(files), std::move(folder));
}

bool EditorApplication::IsImporting() const
{
    return m_cook && (m_cook->IsBusy() || !m_scene || (m_assetCatalog && m_assetCatalog->GetGeneration() == 0)
                      || (!m_options.add.empty() && !m_hasAddedFromOptions));
}

void EditorApplication::UpdateImport()
{
    if (!m_cook)
    {
        return;
    }
    RunImportOptions();
    CookUncooked();
    m_cook->SetProfile(CVarCookProfile.Get());
    std::optional<editor::CookResult> result = m_cook->Update(!m_assetCatalog->IsScanning());
    if (!result)
    {
        return;
    }
    if (result->m_errors.empty() && !m_scene->ReloadAssets(result->m_cooked.m_directory))
    {
        result->m_errors.emplace_back("The cooked assets cannot be read");
    }
    const char* const title = result->m_isImport ? "Import" : "Cooking";
    if (!result->m_errors.empty())
    {
        std::string text;
        for (std::size_t i = 0; i < result->m_errors.size(); ++i)
        {
            REALITY_LOG(LogEditorApp, Error, "{} failed: {}", title, result->m_errors[i]);
            if (i < kShownErrors)
            {
                text += result->m_errors[i] + "\n";
            }
        }
        text += "\nThe assets stay as they were. The console has the whole report.";
        m_hasAddedFromOptions = true; // There is nothing to wait for.
        m_shell->GetDialogs().ShowMessage(std::string(title) + " failed", text, editorui::MessageSeverity::Error);
        return;
    }
    REALITY_LOG(LogEditorApp, Info, "{} finished, {}", title, result->m_summary);
    m_assetCatalog->SetCooked(result->m_cooked.m_directory, result->m_cooked.m_indexFile);
    m_readyFrames = 0; // The new assets still have to load.
    if (result->m_isImport)
    {
        for (const std::string& asset : result->m_assets)
        {
            REALITY_LOG(LogEditorApp, Info, "Imported {}", asset);
        }
        m_shell->GetToasts().Show(editorui::MessageSeverity::Success,
                                  "Imported " + std::to_string(result->m_assets.size()) + " asset(s)",
                                  result->m_assets.empty() ? std::string() : result->m_assets.front());
        m_shell->GetPanels().Focus("assets");
        m_assetBrowser->Select(std::move(result->m_assets));
    }
}

void EditorApplication::CookUncooked()
{
    if (m_assetCatalog->IsScanning() || m_assetCatalog->GetGeneration() == m_checkedGeneration)
    {
        return;
    }
    m_checkedGeneration = m_assetCatalog->GetGeneration();
    const auto roots = editor::CookWorkspace::CookedRoots(m_cook->GetDesc().m_roots);
    for (const editor::AssetCatalogEntry& entry : m_assetCatalog->GetData().m_entries)
    {
        const bool isSource = !entry.m_isCooked && !entry.m_file.empty()
            && std::ranges::any_of(roots, [&entry](const std::filesystem::path& root) {
                   const std::filesystem::path relative = entry.m_file.lexically_relative(root);
                   return !relative.empty() && *relative.begin() != "..";
               });
        if (isSource && m_requestedCooks.insert(entry.m_id.m_value).second)
        {
            m_cook->Cook();
        }
    }
}

void EditorApplication::RunImportOptions()
{
    if (m_assetCatalog->GetGeneration() == 0)
    {
        return;
    }
    if (!m_hasImportedFromOptions)
    {
        m_hasImportedFromOptions = true;
        std::vector<std::filesystem::path> files;
        std::string_view rest = m_options.import;
        while (!rest.empty())
        {
            const std::size_t comma = rest.find(',');
            if (auto file = core::Paths::FromUtf8(rest.substr(0, comma)))
            {
                files.push_back(std::move(*file));
            }
            rest.remove_prefix(comma == std::string_view::npos ? rest.size() : comma + 1);
        }
        Import(std::move(files));
    }
    if (m_hasAddedFromOptions || m_options.add.empty() || m_cook->IsBusy() || m_assetCatalog->IsScanning()
        || m_scene->GetStatus() != editor::SceneSessionStatus::Ready)
    {
        return;
    }
    for (const editor::AssetCatalogEntry& entry : m_assetCatalog->GetData().m_entries)
    {
        if (entry.m_path == m_options.add && entry.m_type == core::AssetType::Mesh && entry.m_isCooked)
        {
            const editor::EditorCamera& camera = m_viewport->GetCamera();
            AddToScene(entry.m_id, camera.GetPosition() + camera.GetForward() * double{CVarAddDistance.Get()});
            m_hasAddedFromOptions = true;
            m_readyFrames = 0;
            return;
        }
    }
}

void EditorApplication::DrawDeploy()
{
    if (!m_cook)
    {
        ImGui::TextWrapped("The editor only reads cooked assets here: there is nothing to cook.");
        return;
    }
    ImGui::TextWrapped("The viewport shows the assets cooked for this target.");
    const std::string current = CVarCookProfile.Get();
    const std::string editorTarget = std::string("Editor platform (") + REALITY_EDITOR_PLATFORM + ")";
    if (ImGui::BeginCombo("Target", current.empty() ? editorTarget.c_str() : current.c_str()))
    {
        if (ImGui::Selectable(editorTarget.c_str(), current.empty()))
        {
            CVarCookProfile.Set(std::string());
        }
        for (const std::string& profile : m_profiles)
        {
            if (ImGui::Selectable(profile.c_str(), current == profile))
            {
                CVarCookProfile.Set(profile);
            }
        }
        ImGui::EndCombo();
    }
    if (m_profiles.empty())
    {
        ImGui::TextDisabled("Assets.rcook has no deployment profiles.");
    }
}

void EditorApplication::ConfirmAssetSettings(std::function<void()> proceed)
{
    if (!m_assetInspector || !m_assetInspector->HasUnappliedChanges())
    {
        proceed();
        return;
    }
    m_shell->GetDialogs().ShowConfirm(
        {.title = "Unapplied asset settings",
         .message = "The settings of the selected assets have changes that were not applied.",
         .confirmLabel = "Apply",
         .alternativeLabel = "Discard"},
        [this, proceed] {
            if (m_assetInspector->ApplyChanges())
            {
                proceed();
            }
        },
        {},
        [this, proceed] {
            m_assetInspector->DiscardChanges();
            proceed();
        });
}

} // namespace reality::editorapp
