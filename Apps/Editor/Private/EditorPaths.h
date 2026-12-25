#pragma once

#include <filesystem>
#include <optional>

namespace reality::editorapp
{

// Where the editor reads and writes. Nothing depends on the working directory or on the build machine.
class EditorPaths
{
public:
    // Folder of the executable, with Config/, Shaders/ and Templates/ next to it. Nothing if the system does not tell.
    static std::optional<EditorPaths> Find();

    std::filesystem::path GetScalabilityConfig() const { return m_root / "Config" / "Scalability.ini"; }
    const std::filesystem::path& GetRoot() const noexcept { return m_root; }
    std::filesystem::path GetShaderDirectory() const { return m_root / "Shaders"; }
    std::filesystem::path GetTemplatesDirectory() const { return m_root / "Templates"; }
    std::filesystem::path GetSamplesFile() const { return m_root / "SampleProjects.ini"; } // Written by the build.

    // In the data folder of the user, apart from that of Sandbox. Empty if the system has none.
    static std::filesystem::path GetUserConfig();
    static std::filesystem::path GetPipelineCacheDirectory();
    static std::filesystem::path GetLayoutFile();
    static std::filesystem::path GetRecentProjectsFile();
    static std::filesystem::path GetDefaultProjectsDirectory(); // Where the first new project goes.

private:
    explicit EditorPaths(std::filesystem::path root);

    std::filesystem::path m_root;
};

} // namespace reality::editorapp
