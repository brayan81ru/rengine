#pragma once

#include <RealityCore/Project/ProjectLayout.h>

#include <filesystem>
#include <string>
#include <vector>

namespace reality::cooker
{

class CookReport;

// Writes the Game/ of core::GameContentLocator:
//
//   Project.rproject       written again: only what ProjectDescriptor has
//   ProjectSettings/       Engine.ini (DeployedConfig); Scalability.ini and Layers.ini, if the project has them
//   Cooked/                Assets.rmanifest, the files that it lists and Pipelines.rpipelines
//
// Never a folder as it is: the cooked one of the project keeps files of previous cooks.
//
// Stateless. Blocking. Threads: any.
class GameFolderWriter
{
public:
    GameFolderWriter() = delete;

    // cooked: the output of a cook that has just succeeded. folder: must not exist.
    // Adds each file to files, relative to folder and with '/'. false, with the reasons in report, if:
    // - the startup scene is not in the manifest as a scene;
    // - a file of the manifest is not there or has another size;
    // - Pipelines.rpipelines cannot be opened. Without it, as in a game without materials, it is a warning.
    [[nodiscard]] static bool Write(const core::ProjectLayout& project, const std::filesystem::path& cooked,
                                    const std::filesystem::path& folder, std::vector<std::string>& files,
                                    CookReport& report);
};

} // namespace reality::cooker
