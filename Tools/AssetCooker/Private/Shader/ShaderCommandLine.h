#pragma once

#include <Shader/ShaderCompileRequest.h>
#include <Shader/ShaderLayoutRequest.h>
#include <Shader/ShaderTools.h>

#include <optional>
#include <span>
#include <string>
#include <variant>

namespace reality::cooker
{

// The command line of ShaderCooker, see Usage. "--cvar" is read by core::CVarCommandLine; here it is only skipped.
class ShaderCommandLine
{
public:
    struct Command
    {
        ShaderTools tools; // Without timeout: it is a CVar.
        std::variant<ShaderCompileRequest, ShaderLayoutRequest> request;
    };

    // Arguments without the program name. Empty result, with the reason in error, if they are wrong: nothing
    // of them reaches dxc unless it has the expected form.
    static std::optional<Command> Parse(std::span<const std::string> arguments, std::string& error);

    static const char* Usage() noexcept;
};

} // namespace reality::cooker
