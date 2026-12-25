#include "EditorPaths.h"

#include <RealityCore/Platform/PlatformPaths.h>

#include <utility>

namespace reality::editorapp
{
namespace
{

std::filesystem::path UserFile(const char* name)
{
    const std::optional<std::filesystem::path> data = core::PlatformPaths::UserDataDirectory();
    return data ? *data / "RealityEngine" / name : std::filesystem::path();
}

} // namespace

EditorPaths::EditorPaths(std::filesystem::path root)
    : m_root(std::move(root))
{
}

std::optional<EditorPaths> EditorPaths::Find()
{
    const std::optional<std::filesystem::path> executable = core::PlatformPaths::ExecutablePath();
    if (!executable)
    {
        return std::nullopt;
    }
    return EditorPaths(executable->parent_path());
}

std::filesystem::path EditorPaths::GetUserConfig()
{
    return UserFile("Editor.ini");
}

std::filesystem::path EditorPaths::GetPipelineCache()
{
    return UserFile("Editor.pipelinecache");
}

std::filesystem::path EditorPaths::GetLayoutFile()
{
    return UserFile("EditorLayout.txt");
}

std::filesystem::path EditorPaths::GetRecentProjectsFile()
{
    return UserFile("RecentProjects.ini");
}

std::filesystem::path EditorPaths::GetDefaultProjectsDirectory()
{
    return UserFile("Projects");
}

} // namespace reality::editorapp
