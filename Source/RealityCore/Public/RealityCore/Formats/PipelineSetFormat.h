#pragma once

#include <cstdint>
#include <string_view>

namespace reality::core
{

// Constants of the pipeline set, a container of the sections in PipelineSetSection: every material program that the game may
// use, so that its pipelines can be created before they are needed. See AssetFileHeader and
// docs/architecture/pipeline-cache.md.
//
// The cooker writes it next to the manifest. It is the same for every GPU: each computer creates from it the pipelines that
// its own passes and capabilities need. It has no entry in the manifest, and a game without it works: its materials are
// found out as they load.
struct PipelineSetFormat
{
    static constexpr std::uint32_t kMagic = 0x53505052; // "RPPS"
    static constexpr std::uint16_t kVersion = 1;
    static constexpr std::string_view kFileName = "Pipelines.rpipelines"; // At the root of the cooked assets.
    static constexpr std::uint32_t kMaxPrograms = 16384; // The reader rejects more, and the cooker does not write them.
};

} // namespace reality::core
