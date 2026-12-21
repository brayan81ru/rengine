#include <RealityCore/Platform/PlatformPaths.h>

#include <cstdlib>
#include <system_error>

namespace reality::core
{

std::optional<std::filesystem::path> PlatformPaths::ExecutablePath()
{
    std::error_code error;
    std::filesystem::path path = std::filesystem::read_symlink("/proc/self/exe", error);
    if (error)
    {
        return std::nullopt;
    }
    return path;
}

std::optional<std::filesystem::path> PlatformPaths::UserDataDirectory()
{
    // XDG Base Directory: a relative XDG_DATA_HOME is invalid and must be ignored.
    if (const char* data = std::getenv("XDG_DATA_HOME"); data != nullptr)
    {
        std::filesystem::path path(data);
        if (path.is_absolute())
        {
            return path;
        }
    }
    if (const char* home = std::getenv("HOME"); home != nullptr && *home != '\0')
    {
        return std::filesystem::path(home) / ".local" / "share";
    }
    return std::nullopt;
}

} // namespace reality::core
