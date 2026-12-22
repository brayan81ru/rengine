#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <vector>

namespace reality::core
{

class CVarRegistry;

// Moves the "--cvar name=value" options of a command line to the CommandLine layer.
//
// Syntax: the exact argument "--cvar" followed by another argument, "name=value", split at its first
// '='. Nothing is trimmed or unquoted, which is the job of the shell; the value uses the CVarText
// syntax, and may be empty or contain more '='. The option can be repeated; for a repeated name the
// last valid pair wins, as in CVarRegistry::ReplaceLayer.
//
// Malformed options are logged and skipped, and never stop the others or the startup:
// - "--cvar" at the end, or followed by an argument that starts with "--". That argument is not
//   consumed: it is read as the next option.
// - A pair without '=', with an empty name, or that is not valid UTF-8.
// - The joined form "--cvar=...".
// Every other argument belongs to someone else and is ignored without a message.
//
// Stateless. Safe from any thread, like the registry.
class CVarCommandLine
{
public:
    // Replaces the layer, which ends up empty if there are no valid options. The arguments do not
    // include the program name.
    //
    // Returns the index in arguments of the "--cvar" (or "--cvar=...") of each malformed option, in
    // order. Pairs refused by the registry (name with forbidden characters, invalid value, forbidden
    // by the flags) are logged by it and not returned. An unknown name is not an error: it waits for
    // its CVar to be registered.
    static std::vector<std::size_t> Load(std::span<const std::string> arguments, CVarRegistry& registry);
};

} // namespace reality::core
