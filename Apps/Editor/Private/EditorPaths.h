#pragma once

#include <RealityEditor/Assets/AssetSourceRoot.h>

#include <filesystem>
#include <optional>
#include <vector>

namespace reality::editorapp
{

// Where the editor reads and writes. Nothing depends on the working directory or on the build machine.
class EditorPaths
{
public:
    // Folder of the executable, with Assets/, Config/ and Shaders/ next to it. Nothing if the system does not tell.
    static std::optional<EditorPaths> Find();

    std::filesystem::path GetAssetDirectory() const { return m_root / "Assets"; }
    std::filesystem::path GetProjectConfig() const { return m_root / "Config" / "Engine.ini"; }
    std::filesystem::path GetScalabilityConfig() const { return m_root / "Config" / "Scalability.ini"; }
    const std::filesystem::path& GetRoot() const noexcept { return m_root; }
    std::filesystem::path GetShaderDirectory() const { return m_root / "Shaders"; }

    // The source directories of the project, from AssetSources.txt, which the build writes next to the executable: a line
    // "prefix|directory" each. Empty without it.
    std::vector<editor::AssetSourceRoot> FindSourceRoots() const;

    // In the data folder of the user, apart from that of Sandbox. Empty if the system has none.
    static std::filesystem::path GetUserConfig();
    static std::filesystem::path GetPipelineCache();
    static std::filesystem::path GetLayoutFile();
    static std::filesystem::path GetRecoveryDirectory(); // Of the scene, see SceneRecovery.

private:
    explicit EditorPaths(std::filesystem::path root);

    std::filesystem::path m_root;
};

} // namespace reality::editorapp
