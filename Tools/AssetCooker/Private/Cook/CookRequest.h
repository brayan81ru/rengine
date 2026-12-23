#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace reality::cooker
{

// What the command line asks for.
struct CookRequest
{
    std::filesystem::path sourceDirectory; // Every model and image under it is cooked.
    std::filesystem::path outputDirectory; // Root of the cooked assets.
    // Models to import, relative to the source directory. Not empty: nothing is cooked and there is no output.
    std::vector<std::string> imports;
    bool showHelp = false;
};

} // namespace reality::cooker
