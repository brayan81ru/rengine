#pragma once

#include <cstdint>

namespace reality::assetmeta
{

// Where the game will run. In the files and in the command line: "windows", "linux" and "macos".
enum class CookPlatform : std::uint8_t
{
    Windows, // x64.
    Linux, // x64.
    MacOs, // ARM64.
};

} // namespace reality::assetmeta
