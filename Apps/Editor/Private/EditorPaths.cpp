#include "EditorPaths.h"

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformPaths.h>

#include <string_view>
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

std::vector<editor::AssetSourceRoot> EditorPaths::FindSourceRoots() const
{
    std::vector<editor::AssetSourceRoot> roots;
    const std::optional<std::string> text = core::FileSystem::ReadText(m_root / "AssetSources.txt");
    std::string_view rest = text ? std::string_view(*text) : std::string_view();
    while (!rest.empty())
    {
        const std::size_t end = rest.find('\n');
        std::string_view line = rest.substr(0, end);
        rest.remove_prefix(end == std::string_view::npos ? rest.size() : end + 1);
        if (line.ends_with('\r'))
        {
            line.remove_suffix(1);
        }
        const std::size_t separator = line.find('|');
        if (separator == std::string_view::npos)
        {
            continue;
        }
        if (auto directory = core::Paths::FromUtf8(line.substr(separator + 1)))
        {
            roots.push_back({std::move(*directory), std::string(line.substr(0, separator))});
        }
    }
    return roots;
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

std::filesystem::path EditorPaths::GetRecoveryDirectory()
{
    return UserFile("EditorRecovery");
}

} // namespace reality::editorapp
