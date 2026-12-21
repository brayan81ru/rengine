#include <RealityCore/Platform/PlatformConsole.h>

#include <cstdio>

namespace reality::core
{

void PlatformConsole::WriteError(std::string_view utf8) noexcept
{
    std::fwrite(utf8.data(), 1, utf8.size(), stderr);
}

void PlatformConsole::FlushError() noexcept
{
    std::fflush(stderr);
}

} // namespace reality::core
