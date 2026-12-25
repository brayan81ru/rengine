#pragma once

#include <Project/ExportRequest.h>

#include <optional>
#include <span>
#include <string>

namespace reality::cooker
{

// The command that exports a game, the same for the editor, the CI and a person:
//
//   AssetCooker --export --project <dir> --profile <name> [--library <dir>] [--player <dir>] [--output <dir>]
//               [--cvar name=value]...
//
// What it writes is a contract with editor::GameExport. Each line arrives whole and at once, also through a pipe:
//
//   export: <what it is doing>       when each stage starts, for a person: "Cooking assets for Demo"
//   warning: <text>
//   error: <text>
//   exported: <executable>           absolute path, the last line, only if it succeeded
//
// Exit codes, those of the cooker: 0 exported, 1 failed, 2 wrong arguments. Terminating the process at any time leaves the
// previous export whole, or in a state that the next export repairs (ExportOutput).
//
// Stateless. Threads: any.
class ExportCommandLine
{
public:
    ExportCommandLine() = delete;

    // Whether --export is among them: then CookCommandLine is not used.
    static bool IsExport(std::span<const std::string> arguments) noexcept;

    // Empty, with the reason in error: an unknown or repeated argument, one without its value, or a project or a name of a
    // profile that is not valid. It skips --cvar, as CookCommandLine. Whether the profile exists is seen by ProjectExporter.
    static std::optional<ExportRequest> Parse(std::span<const std::string> arguments, std::string& error);

    static const char* Usage() noexcept;
};

} // namespace reality::cooker
