#pragma once

#include <RealityCore/Project/GameContentRequest.h>

#include <string>
#include <vector>

namespace reality::core
{

// --project <folder or Project.rproject>, --library <folder> and --profile <name>, the same in every application that runs a
// game. Relative paths are of the working directory.
//
// A deployed Player (Shipping) does not call it: it only runs the game next to it.
//
// Stateless. Threads: any.
class GameContentCommandLine
{
public:
    GameContentCommandLine() = delete;

    // Moves its options from arguments, UTF-8 and without the name of the program, to request; the others stay for
    // CVarCommandLine. Empty, or what is wrong: a missing value, a repeated option, or --library or --profile without
    // --project.
    [[nodiscard]] static std::string Take(std::vector<std::string>& arguments, GameContentRequest& request);
};

} // namespace reality::core
