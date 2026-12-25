#pragma once

#include <RealityCore/Material/MaterialProgramRef.h>

#include <filesystem>
#include <span>
#include <vector>

namespace reality::engine
{

// The two files of material programs that a running game has: the pipeline set of the cooked assets, which it reads, and the
// recording of what that one did not have, which it writes. See docs/architecture/pipeline-cache.md.
//
// Ownership: none. Threads: the main thread.
class PipelineProgramFiles
{
public:
    PipelineProgramFiles() = delete;

    // The programs of a core::PipelineSetFormat file. Empty, with a warning, if it is not there or is damaged.
    static std::vector<core::MaterialProgramRef> ReadSet(const std::filesystem::path& file);

    // Adds the programs to the text file of the CVar r.Pipelines.RecordFile, keeping what it has. Nothing to do if the CVar
    // is empty, without programs or in Shipping.
    static void Record(std::span<const core::MaterialProgramRef> programs);
};

} // namespace reality::engine
