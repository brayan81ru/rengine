#include <RealityCore/Platform/PlatformCommandLine.h>

#include <RealityCore/Platform/Utf8.h>

#include <crt_externs.h>

namespace reality::core
{

std::optional<std::vector<std::string>> PlatformCommandLine::GetArguments()
{
    const int* count = _NSGetArgc();
    char*** arguments = _NSGetArgv();
    if (count == nullptr || arguments == nullptr || *arguments == nullptr)
    {
        return std::nullopt;
    }
    std::vector<std::string> result;
    for (int i = 1; i < *count; ++i) // The first one is the program name.
    {
        const char* argument = (*arguments)[i];
        result.emplace_back(argument != nullptr && Utf8::IsValid(argument) ? argument : "");
    }
    return result;
}

} // namespace reality::core
