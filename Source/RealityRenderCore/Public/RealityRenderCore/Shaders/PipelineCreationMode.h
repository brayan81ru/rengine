#pragma once

#include <cstdint>

namespace reality::rendercore
{

// Values of the CVar r.Pipelines.CreationMode, see PipelineLibrary.
enum class PipelineCreationMode : std::uint8_t
{
    Immediate = 0, // Request returns with the pipeline created: everything is ready after the start.
    Background = 1 // In workers. Meanwhile a fallback is drawn, or nothing.
};

} // namespace reality::rendercore
