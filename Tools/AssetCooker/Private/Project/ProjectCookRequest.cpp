#include <Project/ProjectCookRequest.h>

#include <RealityAssetMeta/CookPlatforms.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Project/ProjectFile.h>

#include <algorithm>
#include <cstdint>
#include <system_error>

namespace reality::cooker
{

namespace
{

namespace fs = std::filesystem;

constexpr std::uintmax_t kMaxProjectFileBytes = 64 * 1024;

// The rule of Assets.rcook: the name is a folder of Library/, so it is checked before it is used.
bool IsProfileName(std::string_view name) noexcept
{
    return name.size() <= 64 && std::all_of(name.begin(), name.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '_' ||
               c == '-';
    });
}

bool IsSameOrInside(const fs::path& path, const fs::path& directory)
{
    std::error_code error;
    const fs::path inner = fs::weakly_canonical(path, error);
    const fs::path outer = fs::weakly_canonical(directory, error);
    const fs::path relative = inner.lexically_relative(outer);
    return !relative.empty() && *relative.begin() != "..";
}

} // namespace

std::string ProjectCookRequest::Apply(const core::ProjectLayout& project, CookRequest& request)
{
    if (!request.sourceDirectory.empty() || !request.outputDirectory.empty() || !request.cacheDirectory.empty() ||
        !request.indexFile.empty())
    {
        return "--project gives the directories: --source, --output, --cache and --index cannot be given with it";
    }
    std::error_code error;
    const std::uintmax_t size = fs::file_size(project.GetProjectFile(), error);
    const auto text = !error && size <= kMaxProjectFileBytes ? core::FileSystem::ReadText(project.GetProjectFile())
                                                             : std::nullopt;
    if (!text)
    {
        return "Project.rproject cannot be read";
    }
    std::string reason;
    if (!core::ProjectFile::Read(*text, reason))
    {
        return reason;
    }
    request.isProject = true;
    if (!request.imports.empty() || request.createMetadata)
    {
        request.sourceDirectory = project.GetAssetDirectory();
        return {};
    }
    if (!request.platform && request.profile.empty())
    {
        return "--project needs a target: --platform or --profile";
    }
    if (!IsProfileName(request.profile))
    {
        return "not a name of a deployment profile: \"" + request.profile + "\"";
    }
    if (IsSameOrInside(project.GetLibraryDirectory(), project.GetAssetDirectory()))
    {
        return "--library cannot be in the Assets folder of the project";
    }
    const std::string target = request.profile.empty()
        ? core::ProjectLayout::GetPlatformTarget(assetmeta::CookPlatforms::GetName(*request.platform))
        : core::ProjectLayout::GetProfileTarget(request.profile);
    request.sourceDirectory = project.GetAssetDirectory();
    request.outputDirectory = project.GetCookedDirectory(target);
    request.cacheDirectory = project.GetCookCacheDirectory();
    request.indexFile = project.GetCookIndexFile(target);
    request.policyFile = project.GetCookPolicyFile();
    request.pipelineListFile = project.GetPipelineListFile();
    return {};
}

} // namespace reality::cooker
