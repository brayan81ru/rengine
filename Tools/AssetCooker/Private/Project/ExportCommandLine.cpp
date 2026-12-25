#include <Project/ExportCommandLine.h>

#include <RealityAssetMeta/CookPolicyFile.h>

#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <cstddef>

namespace reality::cooker
{

bool ExportCommandLine::IsExport(std::span<const std::string> arguments) noexcept
{
    return std::ranges::find(arguments, "--export") != arguments.end();
}

std::optional<ExportRequest> ExportCommandLine::Parse(std::span<const std::string> arguments, std::string& error)
{
    std::filesystem::path project;
    std::filesystem::path library;
    std::filesystem::path player;
    std::filesystem::path output;
    std::string profile;
    bool isExport = false;
    for (std::size_t i = 0; i < arguments.size(); ++i)
    {
        const std::string& argument = arguments[i];
        if (argument == "--cvar" || argument.starts_with("--cvar="))
        {
            // Its value, unless it is missing: CVarCommandLine reports that.
            if (argument == "--cvar" && i + 1 < arguments.size() && !arguments[i + 1].starts_with("--"))
            {
                ++i;
            }
            continue;
        }
        if (argument == "--export" && !isExport)
        {
            isExport = true;
            continue;
        }
        std::filesystem::path* const path = argument == "--project"   ? &project
                                            : argument == "--library" ? &library
                                            : argument == "--player"  ? &player
                                            : argument == "--output"  ? &output
                                                                      : nullptr;
        if (path == nullptr && argument != "--profile")
        {
            error = "unknown or repeated argument \"" + argument + "\"";
            return std::nullopt;
        }
        const std::string value = i + 1 < arguments.size() ? arguments[i + 1] : std::string();
        const auto converted = core::Paths::FromUtf8(value);
        if (value.empty() || value.starts_with("--") || !converted)
        {
            error = argument + " needs a value";
            return std::nullopt;
        }
        if (path != nullptr ? !path->empty() : !profile.empty())
        {
            error = argument + " is given twice";
            return std::nullopt;
        }
        if (path != nullptr)
        {
            *path = *converted;
        }
        else
        {
            profile = value;
        }
        ++i;
    }
    if (!isExport || project.empty() || profile.empty())
    {
        error = "--export needs --project and --profile";
        return std::nullopt;
    }
    if (!assetmeta::CookPolicyFile::IsValidProfileName(profile))
    {
        error = "not a name of a deployment profile: \"" + profile + "\"";
        return std::nullopt;
    }
    const std::optional<core::ProjectLayout> layout = core::ProjectLayout::Find(project, library, error);
    if (!layout)
    {
        return std::nullopt;
    }
    return ExportRequest{*layout, profile, player, {}, output};
}

const char* ExportCommandLine::Usage() noexcept
{
    return "AssetCooker --export --project <dir> --profile <name> [--library <dir>] [--player <dir>] [--output <dir>]\n"
           "            [--cvar name=value]...\n"
           "Exports the game of a project, for the platform of the profile, into Builds/<profile> or --output. --player is\n"
           "the Player package that the target PlayerPackage of a Shipping preset makes.";
}

} // namespace reality::cooker
