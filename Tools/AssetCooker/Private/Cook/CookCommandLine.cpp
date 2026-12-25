#include <Cook/CookCommandLine.h>

#include <Project/ProjectCookRequest.h>

#include <RealityAssetMeta/CookPlatforms.h>

#include <RealityCore/Platform/Paths.h>

#include <cstddef>

namespace reality::cooker
{

std::optional<CookRequest> CookCommandLine::Parse(std::span<const std::string> arguments, std::string& error)
{
    CookRequest request;
    std::filesystem::path project;
    std::filesystem::path library;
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
        if (argument == "--import")
        {
            if (i + 1 >= arguments.size() || arguments[i + 1].empty() || arguments[i + 1].starts_with("--"))
            {
                error = argument + " needs a model";
                return std::nullopt;
            }
            request.imports.push_back(arguments[++i]);
            continue;
        }
        if (argument == "--create-metadata")
        {
            request.createMetadata = true;
            continue;
        }
        if (argument == "--platform" || argument == "--profile")
        {
            if (i + 1 >= arguments.size() || arguments[i + 1].empty() || arguments[i + 1].starts_with("--"))
            {
                error = argument + " needs a name";
                return std::nullopt;
            }
            if (request.platform || !request.profile.empty())
            {
                error = "only one of --platform and --profile can be given, once";
                return std::nullopt;
            }
            const std::string& name = arguments[++i];
            if (argument == "--profile")
            {
                request.profile = name;
                continue;
            }
            request.platform = assetmeta::CookPlatforms::FindByName(name);
            if (!request.platform)
            {
                error = "unknown platform \"" + name + "\": windows, linux or macos";
                return std::nullopt;
            }
            continue;
        }
        if (argument != "--source" && argument != "--output" && argument != "--cache" && argument != "--index" &&
            argument != "--project" && argument != "--library" && argument != "--shaders" && argument != "--engine-content" &&
            argument != "--shader-cache" && argument != "--dxc" && argument != "--spirv-val" &&
            argument != "--shader-include")
        {
            error = "unknown argument \"" + argument + "\"";
            return std::nullopt;
        }
        std::filesystem::path& target = argument == "--source"    ? request.sourceDirectory
                                        : argument == "--output"  ? request.outputDirectory
                                        : argument == "--cache"   ? request.cacheDirectory
                                        : argument == "--index"   ? request.indexFile
                                        : argument == "--project" ? project
                                        : argument == "--shaders" ? request.shaderDirectory
                                        : argument == "--engine-content" ? request.engineContentDirectory
                                        : argument == "--shader-cache"   ? request.shaderCacheDirectory
                                        : argument == "--dxc"            ? request.shaderCompiler
                                        : argument == "--spirv-val"      ? request.shaderValidator
                                        : argument == "--shader-include" ? request.shaderSourceDirectory
                                                                  : library;
        const auto path = i + 1 < arguments.size() ? core::Paths::FromUtf8(arguments[i + 1]) : std::nullopt;
        if (!path || path->empty())
        {
            error = argument + " needs a path";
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
    const bool isCook = request.imports.empty() && !request.createMetadata;
    if (!isCook && (!request.outputDirectory.empty() || !request.cacheDirectory.empty() || !request.indexFile.empty() ||
                    !request.shaderDirectory.empty() || request.platform || !request.profile.empty()))
    {
        error = "--import and --create-metadata cook nothing: they only take --source and --cvar";
        return std::nullopt;
    }
    if (!request.imports.empty() && request.createMetadata)
    {
        error = "--import and --create-metadata cannot be used together";
        return std::nullopt;
    }
    if (!library.empty() && (project.empty() || !isCook))
    {
        error = "--library is where a cook of a --project writes";
        return std::nullopt;
    }
    if (!project.empty())
    {
        const std::optional<core::ProjectLayout> layout = core::ProjectLayout::Find(project, library, error);
        if (!layout)
        {
            return std::nullopt;
        }
        error = ProjectCookRequest::Apply(*layout, request);
        if (!error.empty())
        {
            return std::nullopt;
        }
        return request;
    }
    if (request.sourceDirectory.empty() || (request.outputDirectory.empty() && isCook))
    {
        error = "--source and --output (or --import, or --create-metadata), or --project, are required";
        return std::nullopt;
    }
    return request;
}

const char* CookCommandLine::Usage() noexcept
{
    return "AssetCooker --source <dir> --output <dir> [--platform <name> | --profile <name>] [--cache <dir>]\n"
           "            [--index <file>] [--shaders <dir>] [--engine-content <dir>] [--cvar name=value]...\n"
           "AssetCooker --project <dir> [--library <dir>] (--platform <name> | --profile <name>) [--cvar name=value]...\n"
           "Cooks Assets/ of a project into its Library/, or into --library, with ProjectSettings/Assets.rcook. --import\n"
           "and --create-metadata take --project instead of --source too.\n"
           "Material graphs (.rmatgraph) are compiled with [--dxc <file>] [--spirv-val <file>] [--shader-include <dir>]\n"
           "and cached in [--shader-cache <dir>], by default in Shaders/ of --cache.\n"
           "AssetCooker --compile-graph <file.rmatgraph> --name <path.rmat> --output <file.rmat> [--shader-cache <dir>]\n"
           "Cooks every .glb, .obj, image (png, jpg, tga, tif, hdr, exr) and font (ttf, otf) under the source directory,\n"
           "with the settings of their .rmeta and Assets.rcook, and writes Assets.rmanifest and Pipelines.rpipelines.\n"
           "--engine-content cooks the content of the engine too; with --project, by default Content/ next to the cooker.\n"
           "It warns of material programs without compiled SPIR-V in --shaders (by default Shaders/ next to the cooker).\n"
           "AssetCooker --source <dir> --import <model>... [--cvar name=value]...\n"
           "Imports .glb or .obj models of the source directory, by their relative paths: writes their materials and\n"
           "textures next to them, without replacing any, and their slots in <model>.rmeta. Nothing is cooked.\n"
           "AssetCooker --source <dir> --create-metadata\n"
           "Writes the .rmeta that are missing and moves the .rimport files into them.";
}

} // namespace reality::cooker
