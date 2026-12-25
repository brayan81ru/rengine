#pragma once

#include <span>
#include <string>

namespace reality::editor
{

struct EditorOptions;

// Reads EditorOptions from the arguments of core::PlatformCommandLine. Threads: any.
class EditorCommandLine
{
public:
    EditorCommandLine() = delete;

    // arguments: UTF-8, without the name of the program. "--cvar" and its value are skipped: they are for
    // core::ConfigSession. Relative paths stay relative to the working directory.
    //
    // Returns empty, or the reason why they are not valid: an unknown option, one without value, a number that is not
    // one. options is then unchanged.
    static std::string Parse(std::span<const std::string> arguments, EditorOptions& options);
};

} // namespace reality::editor
