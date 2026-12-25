#include <RealityCore/Project/GameContentLocator.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Project/ProjectFile.h>
#include <RealityCore/Project/ProjectLayout.h>

#include <algorithm>
#include <cstdint>
#include <system_error>
#include <utility>

namespace reality::core
{
namespace
{

constexpr std::uintmax_t kMaxProjectFileBytes = 64 * 1024;

// It names a folder of Library/: the characters of the profiles of Assets.rcook, never a path.
bool IsProfileName(std::string_view name) noexcept
{
    return name.size() <= 64 && std::all_of(name.begin(), name.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '_' ||
               c == '-';
    });
}

} // namespace

std::optional<GameContent> GameContentLocator::Find(const GameContentRequest& request, std::string& error)
{
    const bool isDeployed = request.m_project.empty();
    if (!IsProfileName(request.m_profile))
    {
        error = "not a name of a deployment profile: \"" + request.m_profile + "\"";
        return std::nullopt;
    }
    const std::optional<ProjectLayout> layout = ProjectLayout::Find(
        isDeployed ? request.m_deployedDirectory : request.m_project, request.m_library, error);
    if (!layout)
    {
        return std::nullopt;
    }
    std::error_code status;
    const std::uintmax_t size = std::filesystem::file_size(layout->GetProjectFile(), status);
    const auto text = !status && size <= kMaxProjectFileBytes ? FileSystem::ReadText(layout->GetProjectFile())
                                                              : std::nullopt;
    if (!text)
    {
        error = "Project.rproject cannot be read";
        return std::nullopt;
    }
    auto descriptor = ProjectFile::Read(*text, error);
    if (!descriptor)
    {
        return std::nullopt;
    }
    GameContent content;
    content.m_descriptor = std::move(*descriptor);
    content.m_configFile = layout->GetConfigFile();
    content.m_layersFile = layout->GetLayersFile();
    if (std::filesystem::is_regular_file(layout->GetScalabilityFile(), status))
    {
        content.m_scalabilityFile = layout->GetScalabilityFile();
    }
    content.m_cookedDirectory = isDeployed ? layout->GetRoot() / std::string(kCookedFolder)
        : layout->GetCookedDirectory(request.m_profile.empty() ? ProjectLayout::GetPlatformTarget(request.m_platform)
                                                               : ProjectLayout::GetProfileTarget(request.m_profile));
    return content;
}

} // namespace reality::core
