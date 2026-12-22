#pragma once

#include <string_view>

namespace reality::core
{

// Rules of the logical paths of assets, see docs/formats/README.md and AssetId. The cooker and the runtime
// share them: checking a path that comes from a file is what keeps it inside the root of the assets.
//
// Threads: safe from any thread.
class AssetPath
{
public:
    static bool IsValid(std::string_view path) noexcept;

    // Whether Windows would open a device instead of a file with this name: CON, PRN, AUX, NUL, COM1 to COM9
    // and LPT1 to LPT9, in any case, alone or followed by an extension ("aux.dds", "NUL.tar.gz", "con .dds").
    // component is what is between two '/'. IsValid already rejects these names, on every platform.
    // Source: https://learn.microsoft.com/en-us/windows/win32/fileio/naming-a-file
    static bool IsReservedName(std::string_view component) noexcept;
};

} // namespace reality::core
