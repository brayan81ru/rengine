#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace reality::cooker
{

// The last check of an export, before it replaces the previous one: that nothing of the development is in the folder of the game.
// The export only copies files that are in a list, so finding something here is an error of the engine or of the package.
//
// Stateless. Blocking. Threads: any.
class ExportAudit
{
public:
    ExportAudit() = delete;

    // The files, relative to folder, that must not be distributed, by their name without looking at the case:
    // - metadata: .rmeta, .rimport, .rcook, Tags.txt, Pipelines.txt, the index and the cache of the cooker;
    // - sources: models, images that are not .dds, .ttf, .otf, .rmaterial, .rmatinst, .rmatgraph, .hlsl, .hlsli;
    // - of the build: .pdb, .dSYM, .lib, .a, .exp, .ilk, and anything of Shaders/Test/;
    // - caches of pipelines: Pipelines-*.cache;
    // - links of any kind.
    // The images of the bundle of macOS (.icns) are allowed.
    static std::vector<std::string> FindForbidden(const std::filesystem::path& folder);
};

} // namespace reality::cooker
