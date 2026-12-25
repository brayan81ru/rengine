#pragma once

#include <string>
#include <string_view>

namespace reality::cooker
{

// The Engine.ini of a deployed game, made from the one of the project.
//
// Stateless. Threads: any.
class DeployedConfig
{
public:
    DeployedConfig() = delete;

    // Only the section of the CVars, without comments, which are notes of the developers, and without what a game does not
    // use: sys.Editor.*, sys.Cooker.*, sys.Player.*, sys.Capture.* and r.Pipelines.RecordFile. The rest keeps its order and its
    // value, also the names that the cooker does not know: it has only its own CVars.
    static std::string Make(std::string_view projectConfig);

    // sys.Project.StartupScene, or empty.
    static std::string GetStartupScene(std::string_view projectConfig);
};

} // namespace reality::cooker
