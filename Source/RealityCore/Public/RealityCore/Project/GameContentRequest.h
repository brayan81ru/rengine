#pragma once

#include <filesystem>
#include <string>

namespace reality::core
{

// Which game to run. See GameContentLocator.
struct GameContentRequest
{
    std::filesystem::path m_project{}; // --project. Empty: the deployed game.
    std::filesystem::path m_library{}; // --library. Empty: the one of the project.
    std::string m_profile{}; // --profile, a deployment profile that was cooked. Empty: m_platform.

    // Given by the application, not by the command line.
    std::string m_platform{}; // That of the executable: "windows", "linux" or "macos".
    std::filesystem::path m_deployedDirectory{}; // GameContentLocator::kDeployedFolder, next to the executable.
};

} // namespace reality::core
