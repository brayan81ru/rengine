#pragma once

#include <RealityAssetMeta/CookPlatform.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reality::cooker
{

// A Player built in Shipping with all that it needs to run in another machine: Shaders/, Config/, Licenses/ and the runtime
// libraries. The build makes it (target PlayerPackage) and the export only copies it. See PlayerPackageFile.
struct PlayerPackage
{
    struct File
    {
        std::string m_path{}; // Relative to Files/, with '/'. Passes core::AssetPath::IsValid.
        std::uint64_t m_size = 0; // Bytes, to notice a package that was copied by halves.
    };

    std::filesystem::path m_directory{}; // The one of Player.ini.
    assetmeta::CookPlatform m_platform{};
    std::string m_engineVersion{};

    std::string m_folderSuffix{}; // Of the folder of the game: ".app" in macOS, otherwise empty.
    std::string m_executable{}; // One of m_files: "Player.exe", "Player" or "Contents/MacOS/Player".
    std::string m_dataDirectory{}; // Where Shaders/, Config/ and Game/ go: empty, or "Contents/Resources" in macOS.
    std::string m_nameTemplate{}; // One of m_files, XML in which @GAME_NAME@ is replaced: "Contents/Info.plist". Empty: none.
    std::vector<File> m_files{};
};

} // namespace reality::cooker
