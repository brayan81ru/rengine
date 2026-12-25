#include "PlayerPaths.h"

#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformPaths.h>
#include <RealityCore/Project/GameContentLocator.h>

#include <utility>

namespace reality::player
{
namespace
{

// The data folder of the game. Empty if the system has none or the name is not valid.
std::filesystem::path GetUserDirectory(std::string_view gameName)
{
    const std::optional<std::filesystem::path> data = core::PlatformPaths::UserDataDirectory();
    const std::optional<std::filesystem::path> name = core::Paths::FromUtf8(gameName);
    return data && name && !name->empty() ? *data / "RealityEngine" / "Games" / *name : std::filesystem::path();
}

} // namespace

PlayerPaths::PlayerPaths(std::filesystem::path root)
    : m_root(std::move(root))
{
}

std::optional<PlayerPaths> PlayerPaths::Find()
{
    const std::optional<std::filesystem::path> executable = core::PlatformPaths::ExecutablePath();
    if (!executable)
    {
        return std::nullopt;
    }
    return PlayerPaths(executable->parent_path());
}

std::filesystem::path PlayerPaths::GetGameDirectory() const
{
    return m_root / core::GameContentLocator::kDeployedFolder;
}

std::filesystem::path PlayerPaths::GetScalabilityConfig() const
{
    return m_root / "Config" / "Scalability.ini";
}

std::filesystem::path PlayerPaths::GetShaderDirectory() const
{
    return m_root / "Shaders";
}

std::filesystem::path PlayerPaths::GetUserConfig(std::string_view gameName)
{
    const std::filesystem::path directory = GetUserDirectory(gameName);
    return directory.empty() ? directory : directory / "Player.ini";
}

std::filesystem::path PlayerPaths::GetPipelineCache(std::string_view gameName)
{
    const std::filesystem::path directory = GetUserDirectory(gameName);
    return directory.empty() ? directory : directory / "Player.pipelinecache";
}

} // namespace reality::player
