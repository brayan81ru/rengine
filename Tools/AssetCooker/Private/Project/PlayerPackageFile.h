#pragma once

#include <Project/PlayerPackage.h>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace reality::cooker
{

// Reads the package that cmake/PlayerPackage.cmake writes:
//
//   Player.ini    this file, a core::IniDocument, written last
//   Files/        exactly what the folder of the game gets, besides Game/
//
//   [Player]
//   FormatVersion = 1
//   Platform = windows
//   Configuration = Shipping
//   EngineVersion = 0.1.0
//   FolderSuffix =
//   Executable = Player.exe
//   DataDirectory =
//   NameTemplate =
//   [Files]
//   Player.exe = 12345678           Path and size in bytes, one line for each file.
//   Shaders/Tonemap/Tonemap.mainPS.spv = 4321
//
// Stateless. Blocking. Threads: any.
class PlayerPackageFile
{
public:
    PlayerPackageFile() = delete;

    static constexpr std::string_view kFileName = "Player.ini";
    static constexpr std::string_view kFilesFolder = "Files";
    static constexpr std::uint32_t kVersion = 1;

    // Empty, with the reason in error, if:
    // - it cannot be read, is of another version, or is not of a Shipping build;
    // - a path is not valid, or two differ only in case;
    // - the executable or the template are not in the list;
    // - a file of the list is not there, is a link, or has another size.
    // What is in Files/ and not in the list is ignored, and so never exported.
    static std::optional<PlayerPackage> Read(const std::filesystem::path& directory, std::string& error);
};

} // namespace reality::cooker
