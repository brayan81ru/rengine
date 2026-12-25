#pragma once

#include <RealityEditor/Import/ImportPlan.h>

#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>

namespace reality::editor
{

// Which files an import copies, and under which names. It only reads: nothing is written.
//
// The files of the user are untrusted: a .obj or a .mtl only brings files that are inside its own folder, no file is
// larger than maxFileBytes, and no asset of the project is replaced: a taken name gets a number, and a file that is
// already there with the same content is not copied again.
//
// Stateless. Threads: any.
class ImportPlanner
{
public:
    ImportPlanner() = delete;

    // The patterns of the files that can be imported, such as "*.glb;*.png".
    static const char* GetPatterns() noexcept;

    // selected: files, and folders, which keep their structure. folder: of the project, where they go, empty or without
    // '/' at the end. sourceDirectory: where the sources are now.
    static ImportPlan Plan(std::span<const std::filesystem::path> selected, std::string_view folder,
                           const std::filesystem::path& sourceDirectory, std::uintmax_t maxFileBytes);
};

} // namespace reality::editor
