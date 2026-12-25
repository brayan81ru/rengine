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
    if (const auto layers = core::FileSystem::ReadText(folders.GetLayersFile()))
    {
        std::vector<std::string> errors;
        engine::LayerFile::Read(*layers, project->m_layers, errors);
        for (const std::string& reason : errors)
        {
            REALITY_LOG(LogEditor, Warning, "Layers.ini: {}", reason);
        }
    }
    if (const auto tags = core::FileSystem::ReadText(folders.GetTagsFile()))
    {
        project->m_tags.Read(*tags);
    }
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
    // Against what the files say, so that their comments stay while nothing changes.
    engine::LayerRegistry layers;
    if (const auto text = core::FileSystem::ReadText(m_layout.GetLayersFile()))
    {
        std::vector<std::string> errors;
        engine::LayerFile::Read(*text, layers, errors);
    }
    engine::TagNames tags;
    if (const auto text = core::FileSystem::ReadText(m_layout.GetTagsFile()))
    {
        tags.Read(*text);
    }
    bool isSaved = true;
    if (const std::string current = engine::LayerFile::Write(m_layers); current != engine::LayerFile::Write(layers))
    {
        isSaved = Write(m_layout.GetLayersFile(), current);
    }
    if (const std::string current = m_tags.Write(); current != tags.Write())
    {
        isSaved = Write(m_layout.GetTagsFile(), current) && isSaved;
    }
    return isSaved;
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
