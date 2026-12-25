#pragma once

#include <RealityEditor/Assets/AssetSourceRoot.h>
#include <RealityEditor/Import/CookedState.h>

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace reality::editor
{

// The directory where the editor cooks:
//
//   Source/      a copy of the source roots without prefix, merged as the build does it, where an import is tried out
//   Cooked<n>/   the output of each cook that succeeded, a new directory every time, and Index<n>.json
//   Cache/       the --cache of the cooker
//   current.txt  which one is in use, its profile and the sources that it is of
//
// A cook never writes over assets that are in use, so one that fails leaves them as they were.
//
// Stateless: everything is in the disk. Threads: any, but one at a time on a directory.
class CookWorkspace
{
public:
    CookWorkspace() = delete;

    // Those that are cooked: the ones without prefix. The first one receives what is imported.
    static std::vector<std::filesystem::path> CookedRoots(std::span<const AssetSourceRoot> roots);

    // Makes Source/ equal to the roots. Empty, or why it could not.
    static std::string Sync(std::span<const std::filesystem::path> roots, const std::filesystem::path& staging);

    // The files of staging that no root has, such as what an import added, copied into the first root. Empty, or why it
    // could not; then those already copied are removed.
    static std::string CopyNewFiles(const std::filesystem::path& staging,
                                    std::span<const std::filesystem::path> roots);

    // A directory and an index for the next cook. It removes those that are not in use.
    static CookedState Next(const std::filesystem::path& work, const std::string& profile);

    static bool SetCurrent(const std::filesystem::path& work, const CookedState& state,
                           std::span<const std::filesystem::path> roots);

    // Empty if there is none, or it is of other sources.
    static std::optional<CookedState> FindCurrent(const std::filesystem::path& work,
                                                  std::span<const std::filesystem::path> roots);

    // Whether a file of the roots is newer than the manifest of cooked.
    static bool IsOutdated(const std::filesystem::path& cooked, std::span<const std::filesystem::path> roots);
};

} // namespace reality::editor
