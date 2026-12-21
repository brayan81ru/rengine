#include <RealityCore/Platform/PlatformDebug.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace reality::core
{

bool PlatformDebug::IsDebuggerAttached() noexcept
{
    return IsDebuggerPresent() != FALSE;
}

void PlatformDebug::Break() noexcept
{
    __debugbreak();
}

} // namespace reality::core
