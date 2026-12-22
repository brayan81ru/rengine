#pragma once

#include <RealityEngine/Console/ConsoleCommand.h>

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reality::core
{
class CVarRegistry;
}

namespace reality::engine
{

class ConsoleOutput;

// What can be written in the console: the commands and the CVars. It has no screen nor keyboard, so tests and scripts
// can use it alone.
//
//   r.Outline.Thickness        shows the value, the layer that gives it, the default one and the help
//   r.Outline.Thickness 5      sets it in the Runtime layer: whoever reads it sees it at once, and its callbacks run in
//                              the next DispatchChanges
//   reset <cvar>               removes the value of the Runtime layer
//   find <text>                lists the CVars and commands whose name or help has the text, in any case
//   help [name]                explains one, or how to use the console
//   clear                      empties the output
//
// The value of a CVar of text is the rest of the line, as it is; quotes around all of it are removed. The answer to an
// assignment says the final value, and explains every CVarSetResult that is not Applied: a value of DevelopmentOnly or
// StartupOnly that is rejected must not seem accepted.
//
// Ownership: Console owns one. The CVarRegistry must outlive it.
// Threads: the Game Thread, the one of DispatchChanges.
class ConsoleCommands
{
public:
    // With the commands above.
    explicit ConsoleCommands(core::CVarRegistry& cvars);

    ConsoleCommands(const ConsoleCommands&) = delete;
    ConsoleCommands& operator=(const ConsoleCommands&) = delete;

    // The function must be valid until Remove. A name that is not valid for a CVar, or is of a CVar or of another
    // command, asserts, and it is not added: false.
    bool Add(ConsoleCommand command);

    // false if there is none. Not from the function of a command (asserted).
    bool Remove(std::string_view name);

    // Runs a line. The errors go to output. If a CVar is registered later with the name of a command, the command wins.
    void Execute(std::string_view line, ConsoleOutput& output);

    // Every command and CVar whose name starts with prefix, in any case, sorted by name.
    std::vector<std::string> FindNames(std::string_view prefix) const;

private:
    core::CVarRegistry& m_cvars;
    std::map<std::string, ConsoleCommand, std::less<>> m_commands;
    bool m_isExecuting = false;
};

} // namespace reality::engine
