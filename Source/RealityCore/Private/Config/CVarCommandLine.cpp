#include <RealityCore/Config/CVarCommandLine.h>

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Log/CoreLogCategories.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/Utf8.h>

#include <string_view>

namespace reality::core
{
namespace
{

constexpr std::string_view kOption = "--cvar";
constexpr std::string_view kJoinedOption = "--cvar=";

} // namespace

std::vector<std::size_t> CVarCommandLine::Load(std::span<const std::string> arguments, CVarRegistry& registry)
{
    std::vector<CVarAssignment> assignments;
    std::vector<std::size_t> malformed;
    for (std::size_t i = 0; i < arguments.size(); ++i)
    {
        if (arguments[i].starts_with(kJoinedOption))
        {
            malformed.push_back(i);
            continue;
        }
        if (arguments[i] != kOption)
        {
            continue;
        }
        const std::size_t option = i;
        if (i + 1 == arguments.size() || arguments[i + 1].starts_with("--"))
        {
            malformed.push_back(option);
            continue;
        }
        const std::string& pair = arguments[++i];
        const std::size_t separator = pair.find('=');
        if (separator == std::string::npos || separator == 0 || !Utf8::IsValid(pair))
        {
            malformed.push_back(option);
            continue;
        }
        assignments.push_back({pair.substr(0, separator), pair.substr(separator + 1)});
    }

    registry.ReplaceLayer(CVarLayer::CommandLine, assignments);
    // Only the position: the text may not be valid UTF-8.
    for (const std::size_t index : malformed)
    {
        REALITY_LOG(LogCore, Warning, "Ignored malformed '--cvar' option at command line argument {}", index);
    }
    return malformed;
}

} // namespace reality::core
