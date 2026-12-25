#pragma once

#include <Project/PlayerPackage.h>

#include <filesystem>
#include <optional>
#include <string>

namespace reality::cooker
{

// Finds the PlayerPackage of a platform. The first of these that exists is the one used; if it is not valid it is an error,
// and the next ones are not tried:
//
//   1. given, that of --player.
//   2. <tools>/Players/<platform>/, in an engine that was distributed already built.
//   3. The one that <tools>/Players.ini names for the platform. The build writes that file next to the editor, with
//      the package of its Shipping preset, which may not have been built yet:
//
//        [Players]
//        windows = C:/.../build/windows-shipping/PlayerPackage
//
// Stateless. Blocking. Threads: any.
class PlayerPackageLocator
{
public:
    PlayerPackageLocator() = delete;

    // tools: the folder of AssetCooker. Empty, with the reason in error: without a package, it says the command that builds
    // it, "cmake --build --preset <platform>-shipping --target PlayerPackage". A package of another platform or of
    // another version of the engine than engineVersion is an error too.
    static std::optional<PlayerPackage> Find(assetmeta::CookPlatform platform, const std::filesystem::path& given,
                                             const std::filesystem::path& tools, const std::string& engineVersion,
                                             std::string& error);
};

} // namespace reality::cooker
