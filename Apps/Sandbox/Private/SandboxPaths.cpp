#include "SandboxPaths.h"

#include <RealityCore/Platform/PlatformPaths.h>

#include <utility>

namespace reality::sandbox
{

SandboxPaths::SandboxPaths(std::filesystem::path root)
    : m_root(std::move(root))
{
}

std::optional<SandboxPaths> SandboxPaths::Find()
{
    const std::optional<std::filesystem::path> executable = core::PlatformPaths::ExecutablePath();
    if (!executable)
    {
        return std::nullopt;
    }
    return SandboxPaths(executable->parent_path());
}

std::filesystem::path SandboxPaths::GetUserConfig()
{
    const std::optional<std::filesystem::path> data = core::PlatformPaths::UserDataDirectory();
    return data ? *data / "RealityEngine" / "Sandbox.ini" : std::filesystem::path();
}

std::filesystem::path SandboxPaths::GetPipelineCache()
{
    const std::optional<std::filesystem::path> data = core::PlatformPaths::UserDataDirectory();
    return data ? *data / "RealityEngine" / "Sandbox.pipelinecache" : std::filesystem::path();
}

std::filesystem::path SandboxPaths::GetSceneDirectory()
{
    const std::optional<std::filesystem::path> data = core::PlatformPaths::UserDataDirectory();
    return data ? *data / "RealityEngine" / "Scenes" : std::filesystem::path();
}

} // namespace reality::sandbox
