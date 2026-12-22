#pragma once

#include <filesystem>
#include <optional>

namespace reality::sandbox
{

// Where Sandbox reads and writes. Nothing depends on the working directory or on the build machine.
class SandboxPaths
{
public:
    // Folder of the executable, with Assets/, Config/ and Shaders/ next to it. Nothing if the system does not
    // tell where the executable is.
    static std::optional<SandboxPaths> Find();

    // Cooked assets and their manifest.
    std::filesystem::path GetAssetDirectory() const { return m_root / "Assets"; }
    std::filesystem::path GetProjectConfig() const { return m_root / "Config" / "Engine.ini"; }
    std::filesystem::path GetScalabilityConfig() const { return m_root / "Config" / "Scalability.ini"; }
    std::filesystem::path GetShaderDirectory() const { return m_root / "Shaders"; }

    // In the data folder of the user. Empty if the system has none.
    static std::filesystem::path GetUserConfig();
    // For rhi::PipelineCacheFile, in the same folder. Empty if the system has none.
    static std::filesystem::path GetPipelineCache();
    // Where the scenes of the console are saved. Empty if the system has no data folder.
    static std::filesystem::path GetSceneDirectory();

private:
    explicit SandboxPaths(std::filesystem::path root);

    std::filesystem::path m_root;
};

} // namespace reality::sandbox
