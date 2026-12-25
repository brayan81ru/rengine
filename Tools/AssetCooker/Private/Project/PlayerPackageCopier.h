#pragma once

#include <Project/PlayerPackage.h>

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reality::cooker
{

class CookReport;

// Copies a PlayerPackage into the folder of a game: only the files of its list. The executable takes the name of the game and
// keeps its extension, and the template gets the name, escaped for XML.
//
// Outside of Windows the executable is left with permission to run. From Windows that cannot be written: exporting for Linux
// or macOS adds a warning that says so.
//
// Stateless. Blocking. Threads: any.
class PlayerPackageCopier
{
public:
    PlayerPackageCopier() = delete;

    // gameName: passes core::ProjectFile::IsValidName. folder: of the game, empty; it must exist.
    // Adds each file to files, relative to folder and with '/', and gives the one of the executable in executable.
    // false, with the reason in report, if something cannot be copied or the name collides with another file or folder, such as
    // a game named "Shaders" in Linux.
    [[nodiscard]] static bool Copy(const PlayerPackage& package, std::string_view gameName,
                                   const std::filesystem::path& folder, std::vector<std::string>& files,
                                   std::string& executable, CookReport& report);
};

} // namespace reality::cooker
