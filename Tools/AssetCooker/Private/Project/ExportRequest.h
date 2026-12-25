#pragma once

#include <RealityCore/Project/ProjectLayout.h>

#include <filesystem>
#include <string>

namespace reality::cooker
{

// AssetCooker --project <dir> --profile <name> --export --player <dir> [--output <dir>]
struct ExportRequest
{
    core::ProjectLayout m_project;
    std::string m_profile{}; // Of Assets.rcook. Its platform is that of the game.

    // Player of that platform, built in Shipping, with the files that it reads: Shaders/ and Config/. The cooker does not
    // compile it: it comes from another preset, or from another machine.
    std::filesystem::path m_playerDirectory{};

    std::filesystem::path m_outputDirectory{}; // Empty: Builds/<profile> of the project.
};

} // namespace reality::cooker
