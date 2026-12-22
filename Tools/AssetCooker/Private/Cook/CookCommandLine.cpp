#include <Cook/CookCommandLine.h>

#include <RealityCore/Platform/Paths.h>

#include <cstddef>

namespace reality::cooker
{

std::optional<CookRequest> CookCommandLine::Parse(std::span<const std::string> arguments, std::string& error)
{
    CookRequest request;
    for (std::size_t i = 0; i < arguments.size(); ++i)
    {
        const std::string& argument = arguments[i];
        if (argument == "--help")
        {
            request.showHelp = true;
            return request;
        }
        if (argument == "--cvar" || argument.starts_with("--cvar="))
        {
            // Its value, unless it is missing: CVarCommandLine reports that.
            if (argument == "--cvar" && i + 1 < arguments.size() && !arguments[i + 1].starts_with("--"))
            {
                ++i;
            }
            continue;
        }
        if (argument != "--source" && argument != "--output")
        {
            error = "unknown argument \"" + argument + "\"";
            return std::nullopt;
        }
        std::filesystem::path& target = argument == "--source" ? request.sourceDirectory : request.outputDirectory;
        const auto path = i + 1 < arguments.size() ? core::Paths::FromUtf8(arguments[i + 1]) : std::nullopt;
        if (!path || path->empty())
        {
            error = argument + " needs a directory";
            return std::nullopt;
        }
        if (!target.empty())
        {
            error = argument + " is given twice";
            return std::nullopt;
        }
        target = *path;
        ++i;
    }
    if (request.sourceDirectory.empty() || request.outputDirectory.empty())
    {
        error = "--source and --output are required";
        return std::nullopt;
    }
    return request;
}

const char* CookCommandLine::Usage() noexcept
{
    return "AssetCooker --source <dir> --output <dir> [--cvar name=value]...\n"
           "Cooks every .glb, .obj, image (png, jpg, tga, tif, hdr, exr) and font (ttf, otf) under the source directory and\n"
           "writes Assets.rmanifest.";
}

} // namespace reality::cooker
