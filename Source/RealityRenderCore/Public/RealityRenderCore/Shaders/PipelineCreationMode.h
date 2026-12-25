#pragma once

#include <cstdint>

namespace reality::rendercore
{

// Values of the CVar r.Pipelines.CreationMode, see PipelineLibrary.
enum class PipelineCreationMode : std::uint8_t
{
    // The game does not start until everything that it is known to use is ready. What was not foreseen is as in
    // Background.
    Precompile = 0,
    Background = 1 // The game starts with what it cannot do without. Meanwhile a fallback is drawn, or nothing.
};

} // namespace reality::rendercore
