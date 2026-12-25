#include <RealityCore/Platform/PlatformPaths.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <objbase.h>
#include <shlobj.h>

#include <string>

namespace reality::core
{

std::optional<std::filesystem::path> PlatformPaths::ExecutablePath()
{
    std::wstring buffer(MAX_PATH, L'\0');
    for (;;)
    {
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0)
        {
            return std::nullopt;
        }
        if (length < buffer.size())
        {
            buffer.resize(length);
            return std::filesystem::path(buffer);
        }
        buffer.resize(buffer.size() * 2); // Truncated: retry with more room.
    }
}

std::optional<std::filesystem::path> PlatformPaths::ResourceDirectory()
{
    std::optional<std::filesystem::path> executable = ExecutablePath();
    if (!executable)
    {
        return std::nullopt;
    }
    return executable->parent_path();
}

std::optional<std::filesystem::path> PlatformPaths::UserDataDirectory()
{
    PWSTR folder = nullptr;
    std::optional<std::filesystem::path> result;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, &folder)))
    {
        result.emplace(folder);
    }
    CoTaskMemFree(folder); // Required on failure too.
    return result;
}

} // namespace reality::core
