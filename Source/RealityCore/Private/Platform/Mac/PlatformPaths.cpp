#include <RealityCore/Platform/PlatformPaths.h>

#include <mach-o/dyld.h>

#include <cstdint>
#include <cstdlib>
#include <string>
#include <system_error>

namespace reality::core
{

std::optional<std::filesystem::path> PlatformPaths::ExecutablePath()
{
    std::uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size); // Reports the required size.
    std::string buffer(size, '\0');
    if (size == 0 || _NSGetExecutablePath(buffer.data(), &size) != 0)
    {
        return std::nullopt;
    }
    // The result may contain symlinks and "..".
    std::error_code error;
    std::filesystem::path path = std::filesystem::canonical(std::filesystem::path(buffer.c_str()), error);
    if (error)
    {
        return std::nullopt;
    }
    return path;
}

std::optional<std::filesystem::path> PlatformPaths::ResourceDirectory()
{
    const std::optional<std::filesystem::path> executable = ExecutablePath();
    if (!executable)
    {
        return std::nullopt;
    }
    const std::filesystem::path folder = executable->parent_path();
    const std::filesystem::path contents = folder.parent_path();
    if (folder.filename() == "MacOS" && contents.filename() == "Contents" && contents.parent_path().extension() == ".app")
    {
        return contents / "Resources";
    }
    return folder;
}

std::optional<std::filesystem::path> PlatformPaths::UserDataDirectory()
{
    if (const char* home = std::getenv("HOME"); home != nullptr && *home != '\0')
    {
        return std::filesystem::path(home) / "Library" / "Application Support";
    }
    return std::nullopt;
}

} // namespace reality::core
