#include <RealityCore/Platform/PlatformCommandLine.h>

#include <RealityCore/Platform/Utf8.h>

#include <fstream>
#include <utility>

namespace reality::core
{

std::optional<std::vector<std::string>> PlatformCommandLine::GetArguments()
{
    // Every argument, the program name included, ends with a NUL. Procfs reports a size of zero, so
    // the file is read until its end.
    std::ifstream file("/proc/self/cmdline", std::ios::binary);
    std::string argument;
    if (!std::getline(file, argument, '\0')) // The program name.
    {
        return std::nullopt;
    }
    std::vector<std::string> result;
    while (std::getline(file, argument, '\0'))
    {
        result.push_back(Utf8::IsValid(argument) ? std::move(argument) : std::string());
    }
    if (file.bad())
    {
        return std::nullopt;
    }
    return result;
}

} // namespace reality::core
