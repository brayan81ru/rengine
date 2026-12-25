// EditorApplication with a project: where its cooked assets are, its start scene and what it remembers.
#include "EditorApplication.h"

#include "EditorLog.h"
#include "EditorPaths.h"

#include <RealityAssetMeta/AssetImporterKind.h>
#include <RealityAssetMeta/AssetImporterKinds.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Formats/ManifestFormat.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Documents/SceneDocument.h>
#include <RealityEditor/Import/CookQueue.h>
#include <RealityEditor/Import/CookWorkspace.h>
#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEngine/Project/ProjectSettings.h>

#include <algorithm>
#include <span>
#include <string>
#include <system_error>

namespace reality::editorapp
{
namespace
{

namespace fs = std::filesystem;

core::CVar<std::int32_t> CVarCookTimeout("sys.Editor.Cook.TimeoutSeconds", 1800,
                                         "Longest run of the cooker before it is stopped.");
core::CVar<std::int32_t> CVarImportMaxSize("sys.Editor.Import.MaxFileSizeMB", 1024,
                                           "Largest file that can be imported.");

bool IsCooked(const fs::path& directory)
{
    std::error_code error;
    return fs::exists(directory / std::string(core::ManifestFormat::kFileName), error);
}

// Of the main asset of a source of the engine content.
const char* GetCookedExtension(const fs::path& source)
{
    const auto kind = assetmeta::AssetImporterKinds::FromSourcePath(core::Paths::ToUtf8(source).value_or(std::string()));
    return kind == assetmeta::AssetImporterKind::Model ? ".rmesh"
        : kind == assetmeta::AssetImporterKind::Material ? ".rmat"
                                                         : ".dds";
}

// Whether what was cooked has the content of the engine that is next to the cooker: one cooked before that content
// existed looks up to date, but lacks the default sky.
bool HasEngineContent(const fs::path& cooked, const fs::path& content)
{
    std::error_code error;
    for (fs::recursive_directory_iterator it(content, error), end; !error && it != end; it.increment(error))
    {
        if (it->path().extension() == ".rmeta")
        {
            const fs::path source = it->path().lexically_relative(content).replace_extension(); // Without ".rmeta".
            std::error_code missing;
            if (!fs::exists(cooked / fs::path(source).replace_extension(GetCookedExtension(source)), missing))
            {
                return false;
            }
        }
    }
    return true;
}

} // namespace

void EditorApplication::PrepareAssets(const EditorPaths& paths)
{
    const core::ProjectLayout& layout = m_project->GetLayout();
    const std::string profile = m_project->GetUserState().m_cookProfile;
    const std::vector<fs::path> roots{layout.GetAssetDirectory()};

    editor::CookQueueDesc queue;
    queue.m_cooker = paths.GetRoot() / REALITY_EDITOR_COOKER;
    queue.m_workDirectory = layout.GetEditorCookDirectory();
    queue.m_roots = {{layout.GetAssetDirectory(), {}}};
    queue.m_platform = REALITY_EDITOR_PLATFORM;
    queue.m_policyFile = layout.GetCookPolicyFile();
    queue.m_shaderCache = layout.GetLibraryDirectory() / "ShaderCache";
    m_graphShaderJob.m_cooker = queue.m_cooker;
    m_graphShaderJob.m_workDirectory = layout.GetLibraryDirectory() / "MaterialGraph";
    m_graphShaderJob.m_cacheDirectory = queue.m_shaderCache;
    queue.m_timeout = std::chrono::seconds(std::max(CVarCookTimeout.Get(), 1));
    queue.m_maxImportBytes = static_cast<std::uintmax_t>(std::max(CVarImportMaxSize.Get(), 1)) * 1024u * 1024u;

    // Shown until the cook below ends: what the editor cooked last or what the build or the cooker cooked, the first
    // one that looks up to date.
    const auto current = editor::CookWorkspace::FindCurrent(queue.m_workDirectory, roots);
    const std::string target = profile.empty() ? core::ProjectLayout::GetPlatformTarget(REALITY_EDITOR_PLATFORM)
                                               : core::ProjectLayout::GetProfileTarget(profile);
    const fs::path built = layout.GetCookedDirectory(target);
    const bool isCurrentUsable = current && current->m_profile == profile;
    const fs::path content = paths.GetRoot() / "Content";
    if (isCurrentUsable && !editor::CookWorkspace::IsOutdated(current->m_directory, roots)
        && HasEngineContent(current->m_directory, content))
    {
        m_cookedDirectory = current->m_directory;
        m_cookIndex = current->m_indexFile;
    }
    else if (IsCooked(built) && !editor::CookWorkspace::IsOutdated(built, roots) && HasEngineContent(built, content))
    {
        m_cookedDirectory = built;
        m_cookIndex = layout.GetCookIndexFile(target);
    }
    else if (current)
    {
        m_cookedDirectory = current->m_directory;
        m_cookIndex = current->m_indexFile;
    }
    else if (IsCooked(built))
    {
        m_cookedDirectory = built;
        m_cookIndex = layout.GetCookIndexFile(target);
    }

    // A read only run writes nothing, unless there is nothing at all to show.
    std::error_code error;
    const bool mayCook = !m_project->IsReadOnly() || m_cookedDirectory.empty();
    if (mayCook && fs::is_regular_file(queue.m_cooker, error))
    {
        m_cook = std::make_unique<editor::CookQueue>(std::move(queue), profile);
        // Always: file times do not tell every change (a copy keeps them, a deletion has none, the cooker or the engine
        // shaders may be others). Only the cooker knows, and its caches make an unchanged project cheap.
        m_cook->Cook();
    }
    m_isPreparing = m_cook && m_cookedDirectory.empty();
}

void EditorApplication::UpdatePreparing()
{
    std::optional<editor::CookResult> result = m_cook->Update();
    if (!result)
    {
        return;
    }
    for (const std::string& error : result->m_errors)
    {
        REALITY_LOG(LogEditorApp, Error, "Cooking failed: {}", error);
        m_prepareError += error + "\n";
    }
    if (result->m_errors.empty())
    {
        REALITY_LOG(LogEditorApp, Info, "Cooking finished, {}", result->m_summary);
        m_cookedDirectory = result->m_cooked.m_directory;
        m_cookIndex = result->m_cooked.m_indexFile;
    }
    m_isPreparing = false;
    m_isEditorPending = true; // Built between two frames.
}

void EditorApplication::OpenStartScene()
{
    if (!m_scene)
    {
        return;
    }
    if (!m_options.scene.empty())
    {
        m_scene->Open(m_options.scene);
        return;
    }
    const fs::path assets = m_project->GetLayout().GetAssetDirectory();
    const auto find = [&assets](const std::string& path) {
        const auto relative = core::Paths::FromUtf8(path);
        std::error_code error;
        return relative && !relative->empty() && fs::is_regular_file(assets / *relative, error) ? assets / *relative
                                                                                               : fs::path();
    };
    // Unattended runs do not depend on what the user did last.
    fs::path file = m_project->IsReadOnly() ? fs::path() : find(m_project->GetUserState().m_lastScene);
    const std::string startup = engine::ProjectSettings::GetStartupScene();
    if (file.empty())
    {
        file = find(startup);
    }
    if (!file.empty())
    {
        m_scene->Open(file);
    }
    else
    {
        m_pendingScene = startup; // Its source moved: the catalog knows where it is.
    }
}

void EditorApplication::UpdateProjectScene()
{
    if (!m_pendingScene.empty() && m_assetCatalog->GetGeneration() != 0)
    {
        for (const editor::AssetCatalogEntry& entry : m_assetCatalog->GetData().m_entries)
        {
            if (entry.m_cookedPath == m_pendingScene && !entry.m_file.empty())
            {
                m_scene->Open(entry.m_file);
                m_pendingScene.clear();
                return;
            }
        }
        REALITY_LOG(LogEditorApp, Warning, "The startup scene {} is not in the project", m_pendingScene);
        m_pendingScene.clear();
    }
    if (m_scene->GetStatus() != editor::SceneSessionStatus::Ready || m_scene->GetFile() == m_trackedScene)
    {
        return;
    }
    m_trackedScene = m_scene->GetFile();
    if (m_trackedScene.empty())
    {
        return;
    }
    std::error_code error;
    const fs::path relative = fs::absolute(m_trackedScene, error)
                                  .lexically_normal()
                                  .lexically_relative(m_project->GetLayout().GetAssetDirectory());
    if (!m_project->IsReadOnly() && !relative.empty() && *relative.begin() != "..")
    {
        m_project->GetUserState().m_lastScene = core::Paths::ToUtf8(relative).value_or(std::string());
        static_cast<void>(m_project->SaveUserState());
    }
}

void EditorApplication::SaveSceneFromOptions()
{
    if (m_options.saveScene.empty() || m_hasSavedScene || !m_document
        || m_scene->GetStatus() != editor::SceneSessionStatus::Ready || m_assetCatalog->GetGeneration() == 0)
    {
        return;
    }
    m_hasSavedScene = true;
    if (const std::string error = m_document->Save(m_options.saveScene); !error.empty())
    {
        REALITY_LOG(LogEditorApp, Error, "--save-scene: {}", error);
        m_exitCode = EditorExitCode::Failure;
    }
}

} // namespace reality::editorapp
