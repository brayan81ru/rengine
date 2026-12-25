#include <RealityEditor/Project/EditorProject.h>

#include "EditorLogCategories.h"

#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Project/ProjectFile.h>
#include <RealityEditor/Project/ProjectUserStateFile.h>
#include <RealityEngine/Transform/LayerFile.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <system_error>
#include <utility>

namespace reality::editor
{
namespace
{

namespace fs = std::filesystem;

std::array<unsigned, 3> ParseVersion(std::string_view text)
{
    std::array<unsigned, 3> version{};
    for (unsigned& part : version)
    {
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), part);
        if (error != std::errc())
        {
            break;
        }
        text.remove_prefix(static_cast<std::size_t>(end - text.data()));
        if (!text.starts_with('.'))
        {
            break;
        }
        text.remove_prefix(1);
    }
    return version;
}

bool Write(const fs::path& file, const std::string& text)
{
    if (!core::FileSystem::CreateDirectories(file.parent_path()) || !core::FileSystem::WriteText(file, text))
    {
        REALITY_LOG(LogEditor, Error, "Cannot write {}", core::Paths::ToUtf8(file).value_or("?"));
        return false;
    }
    return true;
}

} // namespace

EditorProject::EditorProject(core::ProjectLayout layout, core::ProjectDescriptor descriptor,
                             std::optional<core::PlatformFileLock> lock)
    : m_layout(std::move(layout))
    , m_descriptor(std::move(descriptor))
    , m_lock(std::move(lock))
    , m_layersFile(m_layout.GetLayersFile())
    , m_tagsFile(m_layout.GetTagsFile())
{
}

std::unique_ptr<EditorProject> EditorProject::Open(core::ProjectLayout layout, ProjectAccess access, std::string& error)
{
    const auto text = core::FileSystem::ReadText(layout.GetProjectFile());
    if (!text)
    {
        error = "Project.rproject cannot be read";
        return nullptr;
    }
    std::optional<core::ProjectDescriptor> descriptor = core::ProjectFile::Read(*text, error);
    if (!descriptor)
    {
        return nullptr;
    }
    std::optional<core::PlatformFileLock> lock;
    if (access == ProjectAccess::Edit)
    {
        const fs::path settings = layout.GetUserSettingsDirectory();
        if (!core::FileSystem::CreateDirectories(settings)
            || !core::FileSystem::CreateDirectories(layout.GetLibraryDirectory()))
        {
            error = "the folders Library/ and UserSettings/ of the project cannot be created";
            return nullptr;
        }
        lock = core::PlatformFileLock::TryAcquire(settings / "Editor.lock");
        if (!lock)
        {
            error = "the project \"" + descriptor->m_name + "\" is already open in another editor";
            return nullptr;
        }
    }
    std::unique_ptr<EditorProject> project(
        new EditorProject(std::move(layout), std::move(*descriptor), std::move(lock)));
    const core::ProjectLayout& folders = project->m_layout;
    project->ReloadLayers();
    project->ReloadTags();
    if (const auto state = core::FileSystem::ReadText(folders.GetUserSettingsDirectory()
                                                      / std::string(ProjectUserStateFile::kFileName)))
    {
        project->m_userState = ProjectUserStateFile::Read(*state);
    }
    return project;
}

std::string EditorProject::GetVersionWarning(const std::string& engineVersion) const
{
    if (ParseVersion(m_descriptor.m_engineVersion) <= ParseVersion(engineVersion))
    {
        return {};
    }
    return "The project was saved by Reality Engine " + m_descriptor.m_engineVersion + ", newer than this editor ("
        + engineVersion + "). Saving it may lose what this version does not know.";
}

bool EditorProject::SaveDescriptor(const core::ProjectDescriptor& descriptor)
{
    if (IsReadOnly())
    {
        return false;
    }
    const fs::path file = m_layout.GetProjectFile();
    const std::string previous = core::FileSystem::ReadText(file).value_or(std::string());
    const std::string text = core::ProjectFile::Write(descriptor, previous);
    if (text != previous && !Write(file, text))
    {
        return false;
    }
    m_descriptor = descriptor;
    return true;
}

bool EditorProject::SaveTagsAndLayers()
{
    if (IsReadOnly())
    {
        return false;
    }
    // Against what the files said, so that their comments stay while nothing changes.
    engine::LayerRegistry layers;
    std::vector<std::string> errors;
    engine::LayerFile::Read(m_layersFile.GetText(), layers, errors);
    engine::TagNames tags;
    tags.Read(m_tagsFile.GetText());

    const auto write = [](SettingsTextFile& file, const std::string& text) {
        std::string error;
        const bool isWritten = file.Write(text, error);
        if (!isWritten)
        {
            REALITY_LOG(LogEditor, Error, "{}", error);
        }
        return isWritten;
    };
    bool isSaved = true;
    if (engine::LayerFile::Write(m_layers) != engine::LayerFile::Write(layers))
    {
        isSaved = write(m_layersFile, engine::LayerFile::Write(m_layers, m_layersFile.GetText()));
    }
    if (const std::string current = m_tags.Write(); current != tags.Write())
    {
        isSaved = write(m_tagsFile, current) && isSaved;
    }
    return isSaved;
}

void EditorProject::ReloadDescriptor()
{
    std::string error;
    const auto text = core::FileSystem::ReadText(m_layout.GetProjectFile());
    if (auto descriptor = text ? core::ProjectFile::Read(*text, error) : std::nullopt)
    {
        m_descriptor = std::move(*descriptor);
    }
}

void EditorProject::ReloadLayers()
{
    std::string error;
    if (!m_layersFile.Read(error))
    {
        REALITY_LOG(LogEditor, Warning, "{}", error);
        return;
    }
    m_layers = engine::LayerRegistry();
    std::vector<std::string> errors;
    engine::LayerFile::Read(m_layersFile.GetText(), m_layers, errors);
    for (const std::string& reason : errors)
    {
        REALITY_LOG(LogEditor, Warning, "Layers.ini: {}", reason);
    }
}

void EditorProject::ReloadTags()
{
    std::string error;
    if (!m_tagsFile.Read(error))
    {
        REALITY_LOG(LogEditor, Warning, "{}", error);
        return;
    }
    m_tags = engine::TagNames();
    m_tags.Read(m_tagsFile.GetText());
}

bool EditorProject::SaveUserState()
{
    if (IsReadOnly())
    {
        return false;
    }
    const fs::path file = m_layout.GetUserSettingsDirectory() / std::string(ProjectUserStateFile::kFileName);
    const auto previous = core::FileSystem::ReadText(file);
    const ProjectUserState saved = previous ? ProjectUserStateFile::Read(*previous) : ProjectUserState{};
    return saved == m_userState || Write(file, ProjectUserStateFile::Write(m_userState));
}

} // namespace reality::editor
