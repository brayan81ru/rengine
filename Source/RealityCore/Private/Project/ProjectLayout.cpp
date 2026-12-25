#include <RealityCore/Project/ProjectLayout.h>

#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Project/ProjectFile.h>

#include <algorithm>
#include <system_error>
#include <utility>

namespace reality::core
{
namespace
{

namespace fs = std::filesystem;

fs::path Absolute(const fs::path& path)
{
    std::error_code error;
    fs::path absolute = fs::absolute(path, error);
    absolute = (error ? path : absolute).lexically_normal();
    // Without the separator at the end that "folder/" keeps.
    return absolute.has_filename() ? absolute : absolute.parent_path();
}

fs::path FromName(std::string_view name)
{
    return Paths::FromUtf8(name).value_or(fs::path("invalid"));
}

} // namespace

ProjectLayout::ProjectLayout(const fs::path& root, const fs::path& library)
    : m_root(Absolute(root))
    , m_library(library.empty() ? m_root / "Library" : Absolute(library))
{
}

std::optional<ProjectLayout> ProjectLayout::Find(const fs::path& project, const fs::path& library, std::string& error)
{
    const std::string shown = Paths::ToUtf8(project).value_or("?");
    std::error_code status;
    const fs::path file = fs::is_directory(project, status) ? project / FromName(ProjectFile::kFileName) : project;
    if (project.empty() || file.filename() != FromName(ProjectFile::kFileName) || !fs::is_regular_file(file, status))
    {
        error = "there is no project in \"" + shown + "\": it has no " + std::string(ProjectFile::kFileName);
        return std::nullopt;
    }
    return ProjectLayout(Absolute(file).parent_path(), library);
}

fs::path ProjectLayout::GetProjectFile() const
{
    return m_root / FromName(ProjectFile::kFileName);
}

fs::path ProjectLayout::GetAssetDirectory() const
{
    return m_root / "Assets";
}

fs::path ProjectLayout::GetSettingsDirectory() const
{
    return m_root / "ProjectSettings";
}

fs::path ProjectLayout::GetConfigFile() const
{
    return GetSettingsDirectory() / "Engine.ini";
}

fs::path ProjectLayout::GetScalabilityFile() const
{
    return GetSettingsDirectory() / "Scalability.ini";
}

fs::path ProjectLayout::GetLayersFile() const
{
    return GetSettingsDirectory() / "Layers.ini";
}

fs::path ProjectLayout::GetTagsFile() const
{
    return GetSettingsDirectory() / "Tags.txt";
}

fs::path ProjectLayout::GetCookPolicyFile() const
{
    return GetSettingsDirectory() / "Assets.rcook";
}

fs::path ProjectLayout::GetPipelineListFile() const
{
    return GetSettingsDirectory() / "Pipelines.txt";
}

std::string ProjectLayout::GetPlatformTarget(std::string_view platform)
{
    return "Platform-" + std::string(platform);
}

std::string ProjectLayout::GetProfileTarget(std::string_view profile)
{
    std::string target = "Profile-" + std::string(profile);
    std::replace(target.begin(), target.end(), ' ', '+');
    return target;
}

fs::path ProjectLayout::GetCookedDirectory(std::string_view target) const
{
    return m_library / "Cooked" / FromName(target);
}

fs::path ProjectLayout::GetCookIndexFile(std::string_view target) const
{
    return m_library / "Index" / FromName(std::string(target) + ".json");
}

fs::path ProjectLayout::GetCookCacheDirectory() const
{
    return m_library / "Cache";
}

fs::path ProjectLayout::GetEditorCookDirectory() const
{
    return m_library / "Editor";
}

fs::path ProjectLayout::GetUserSettingsDirectory() const
{
    return m_root / "UserSettings";
}

fs::path ProjectLayout::GetRecoveryDirectory() const
{
    return GetUserSettingsDirectory() / "Recovery";
}

fs::path ProjectLayout::GetBuildDirectory() const
{
    return m_root / "Builds";
}

} // namespace reality::core
