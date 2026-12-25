#pragma once

#include <RealityCore/Material/MaterialProgramRef.h>

#include <cstddef>
#include <span>
#include <vector>

namespace reality::cooker
{

class PipelineSetWriter
{
public:
    // Bytes of Pipelines.rpipelines. programs: in the order to create them, at least one and at most
    // PipelineSetFormat::kMaxPrograms, without repetitions, with all the options of their shaders.
    static std::vector<std::byte> Write(std::span<const core::MaterialProgramRef> programs);
};

} // namespace reality::cooker
