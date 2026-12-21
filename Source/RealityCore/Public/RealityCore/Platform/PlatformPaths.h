#pragma once

#include <filesystem>
#include <optional>

namespace reality::core
{

// Well-known locations. One implementation per OS in Private/Platform/<OS>.
class PlatformPaths
{
public:
    // Absolute path of the running executable.
    static std::optional<std::filesystem::path> ExecutablePath();

    // Per-user writable root; the application appends its own folder. It may not exist yet.
    // Windows: %LOCALAPPDATA%. Linux: $XDG_DATA_HOME or ~/.local/share.
    // macOS: ~/Library/Application Support.
    static std::optional<std::filesystem::path> UserDataDirectory();
};

} // namespace reality::core
