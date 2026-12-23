#pragma once

#include <Cook/CookRequest.h>

#include <optional>
#include <span>
#include <string>

namespace reality::cooker
{

// AssetCooker --source <dir> (--output <dir> | --import <model>...) [--cvar name=value]... | --help
// "--cvar" is read by core::CVarCommandLine; here it is only skipped.
class CookCommandLine
{
public:
    // Arguments without the program name. Empty result, with the reason in error, if they are wrong.
    static std::optional<CookRequest> Parse(std::span<const std::string> arguments, std::string& error);

    static const char* Usage() noexcept;
};

} // namespace reality::cooker
