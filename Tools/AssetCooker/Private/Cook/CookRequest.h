#pragma once

#include <filesystem>

namespace reality::cooker
{

// What the command line asks for.
struct CookRequest
{
    std::filesystem::path sourceDirectory; // Every model and image under it is cooked.
    std::filesystem::path outputDirectory; // Root of the cooked assets.
    bool showHelp = false;
};

} // namespace reality::cooker
