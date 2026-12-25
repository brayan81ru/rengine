#pragma once

#include <RealityAssetMeta/CookPlatform.h>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace reality::cooker
{

// What the command line asks for.
struct CookRequest
{
    std::filesystem::path sourceDirectory{}; // Every model and image under it is cooked.
    std::filesystem::path outputDirectory{}; // Root of the cooked assets.
    // Models to import, relative to the source directory. Not empty: nothing is cooked and there is no output.
    std::vector<std::string> imports{};
    // The target, at most one of both. Without them, only the settings that are common to all.
    std::optional<assetmeta::CookPlatform> platform{};
    std::string profile{}; // Name of a profile of Assets.rcook.
    std::filesystem::path cacheDirectory{}; // Empty: no cache.
    std::filesystem::path indexFile{}; // Empty: no index. Out of the output directory.
    std::filesystem::path policyFile{}; // Empty: the Assets.rcook at the root of the source directory.
    std::filesystem::path pipelineListFile{}; // ProjectSettings/Pipelines.txt. Empty: none.
    // Compiled shaders, to warn of the programs that have none. Empty: they are not checked.
    std::filesystem::path shaderDirectory{};
    // For an export: a material program that is not registered, not valid or without SPIR-V is an error, not a warning.
    bool requirePrograms = false;
    bool createMetadata = false; // Nothing is cooked and there is no output.
    bool showHelp = false;
    bool isProject = false; // --project was given.
    // --engine-content: Content/ of the engine, cooked next to the sources. Empty: none.
    std::filesystem::path engineContentDirectory{};
    // For an export: only the content of the engine that something cooked depends on.
    bool engineContentOnDemand = false;
    // Of the material graphs. --shader-cache; empty: "Shaders" inside of cacheDirectory, or none without it.
    std::filesystem::path shaderCacheDirectory{};
    // --dxc, --spirv-val and --shader-include. Empty: those that the cooker was built with.
    std::filesystem::path shaderCompiler{};
    std::filesystem::path shaderValidator{};
    std::filesystem::path shaderSourceDirectory{};
};

} // namespace reality::cooker
