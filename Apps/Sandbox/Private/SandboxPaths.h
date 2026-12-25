#pragma once

#include <RealityCore/Project/GameContentLocator.h>

#include <filesystem>
#include <optional>
#include <utility>

namespace reality::sandbox
{

// Where Sandbox reads and writes. Nothing depends on the working directory or on the build machine.
class SandboxPaths
{
public:
    // Folder of the executable, with Game/, Config/ and Shaders/ next to it. Nothing if the system does not
    // tell where the executable is.
    static std::optional<SandboxPaths> Find();

    // The deployed game, see core::GameContentLocator.
    std::filesystem::path GetGameDirectory() const { return m_root / core::GameContentLocator::kDeployedFolder; }

    // Cooked assets and their manifest, of the game that runs.
    const std::filesystem::path& GetAssetDirectory() const noexcept { return m_assetDirectory; }
    void SetAssetDirectory(std::filesystem::path directory) { m_assetDirectory = std::move(directory); }
    std::filesystem::path GetScalabilityConfig() const { return m_root / "Config" / "Scalability.ini"; }
    std::filesystem::path GetShaderDirectory() const { return m_root / "Shaders"; }

    // In the data folder of the user. Empty if the system has none.
    static std::filesystem::path GetUserConfig();
    // For rhi::PipelineCacheFile, a folder below the same one. Empty if the system has none.
    static std::filesystem::path GetPipelineCacheDirectory();
    // Where the scenes of the console are saved. Empty if the system has no data folder.
    static std::filesystem::path GetSceneDirectory();

private:
    explicit SandboxPaths(std::filesystem::path root);

    std::filesystem::path m_root;
    std::filesystem::path m_assetDirectory;
};

} // namespace reality::sandbox
