#pragma once

#include <RealityCore/Project/GameContent.h>
#include <RealityCore/Project/GameContentRequest.h>

#include <optional>
#include <string>
#include <string_view>

namespace reality::core
{

// Finds the content of Player and of Sandbox, which so do not know whether they run a project or a deployed game.
//
// A deployed game is this folder, which the export and the build of the samples write next to the executable:
//
//   Game/Project.rproject
//   Game/ProjectSettings/   Engine.ini, Scalability.ini and Layers.ini, if the project has them
//   Game/Cooked/            cooked assets and Assets.rmanifest; Ticket E.28b replaces it with .pak
//
// It never looks in the working directory nor in the folders above. The editor does not use it: it needs the sources
// (ProjectLayout).
//
// Stateless. Blocking: it reads Project.rproject. Threads: any.
class GameContentLocator
{
public:
    GameContentLocator() = delete;

    static constexpr std::string_view kDeployedFolder = "Game";
    static constexpr std::string_view kCookedFolder = "Cooked";

    // Empty, with the reason in error, if there is no valid Project.rproject.
    static std::optional<GameContent> Find(const GameContentRequest& request, std::string& error);
};

} // namespace reality::core
