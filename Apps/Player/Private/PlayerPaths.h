#pragma once

#include <filesystem>
#include <optional>
#include <string_view>

namespace reality::player
{

// Where Player reads and writes. Nothing depends on the working directory nor on the build machine.
class PlayerPaths
{
public:
    // core::PlatformPaths::ResourceDirectory, with Game/, Config/ and Shaders/ in it. Empty if the system does not tell it.
    static std::optional<PlayerPaths> Find();

    std::filesystem::path GetGameDirectory() const; // core::GameContentLocator::kDeployedFolder.
    std::filesystem::path GetScalabilityConfig() const; // The one of the engine, for a game without its own.
    std::filesystem::path GetShaderDirectory() const;

    // In the data folder of the user, in one for each game by the name of its project, so that two games do not share their
    // settings. Empty if the system has none.
    static std::filesystem::path GetUserConfig(std::string_view gameName);
    static std::filesystem::path GetPipelineCacheDirectory(std::string_view gameName);

private:
    explicit PlayerPaths(std::filesystem::path root);

    std::filesystem::path m_root;
};

} // namespace reality::player
