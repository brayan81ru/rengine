#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace reality::core
{

// Where each thing of a project is. The only place that knows the names of its folders (docs/architecture/projects.md):
//
//   Project.rproject
//   Assets/            sources with their .rmeta; also the scenes. The logical paths are relative to it.
//   ProjectSettings/   Engine.ini, Scalability.ini (optional), Layers.ini, Tags.txt, Pipelines.txt (optional)
//                      and Assets.rcook
//   Library/           regenerable, never in version control: cooked assets, indices and the cache of the cooker
//   UserSettings/      of this user, never in version control: last scene, recovery copies
//   Builds/            exported games, never in version control
//
// It neither creates nor checks anything but what Find says. A value type. Threads: any.
class ProjectLayout
{
public:
    // library: empty for Library/ in the project. The build uses one of its own for the sample projects, so that compiling
    // writes nothing in the source tree. Both become absolute.
    explicit ProjectLayout(const std::filesystem::path& root, const std::filesystem::path& library = {});

    // project: a Project.rproject or the folder that has it. Empty, with the reason in error, if there is no such file. Does
    // not read it: see ProjectFile.
    static std::optional<ProjectLayout> Find(const std::filesystem::path& project, const std::filesystem::path& library,
                                             std::string& error);

    const std::filesystem::path& GetRoot() const noexcept { return m_root; }
    std::filesystem::path GetProjectFile() const;
    std::filesystem::path GetAssetDirectory() const;

    std::filesystem::path GetSettingsDirectory() const;
    std::filesystem::path GetConfigFile() const; // Engine.ini: CVarLayer::Project.
    std::filesystem::path GetScalabilityFile() const; // Replaces the one of the engine, if it exists.
    std::filesystem::path GetLayersFile() const; // See engine::LayerFile.
    std::filesystem::path GetTagsFile() const; // See engine::TagNames::Read.
    std::filesystem::path GetCookPolicyFile() const; // See assetmeta::CookPolicyFile.
    std::filesystem::path GetPipelineListFile() const; // See MaterialProgramList.

    // The folder that a cook is for: the common settings of a platform ("windows", "linux", "macos") or those of a deployment
    // profile. Two different targets never share it, also where the file system ignores the case.
    static std::string GetPlatformTarget(std::string_view platform); // "Platform-windows"
    static std::string GetProfileTarget(std::string_view profile); // "Profile-Windows+High": a space becomes '+'.

    const std::filesystem::path& GetLibraryDirectory() const noexcept { return m_library; }
    std::filesystem::path GetCookedDirectory(std::string_view target) const; // Only cooked assets and their manifest.
    std::filesystem::path GetCookIndexFile(std::string_view target) const; // The --index of the cooker.
    std::filesystem::path GetCookCacheDirectory() const; // Shared by every target.
    std::filesystem::path GetEditorCookDirectory() const; // The editor::CookWorkspace.

    std::filesystem::path GetUserSettingsDirectory() const;
    std::filesystem::path GetRecoveryDirectory() const; // Not in Library/: deleting Library/ never loses work.
    std::filesystem::path GetBuildDirectory() const;

private:
    std::filesystem::path m_root;
    std::filesystem::path m_library;
};

} // namespace reality::core
