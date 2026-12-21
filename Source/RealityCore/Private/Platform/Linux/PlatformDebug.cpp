#include <RealityCore/Platform/PlatformDebug.h>

#include <csignal>
#include <fstream>
#include <string>
#include <string_view>

namespace reality::core
{

bool PlatformDebug::IsDebuggerAttached() noexcept
{
    try
    {
        // "TracerPid: 0" means nobody is tracing the process.
        constexpr std::string_view kKey = "TracerPid:";
        std::ifstream status("/proc/self/status");
        for (std::string line; std::getline(status, line);)
        {
            if (line.starts_with(kKey))
            {
                return line.find_first_not_of(" \t0", kKey.size()) != std::string::npos;
            }
        }
    }
    catch (...)
    {
        return false;
    }
    return false;
}

void PlatformDebug::Break() noexcept
{
    std::raise(SIGTRAP);
}

} // namespace reality::core
