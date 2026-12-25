#pragma once

#include <string>

namespace reality::engine
{

// The settings of a project that the editor and the game share. They are CVars, given by ProjectSettings/Engine.ini, so they
// have the same layers, inspector and command line as any other.
//
// sys.Project.StartupScene: logical path of the scene that the game starts with and that the editor opens the first time,
// such as "Scenes/Main.rscene". As any reference to an asset, it is the path of identity, which does not change when the
// source moves. Empty: none.
//
// Stateless. Threads: any.
class ProjectSettings
{
public:
    ProjectSettings() = delete;

    static std::string GetStartupScene();
};

} // namespace reality::engine
