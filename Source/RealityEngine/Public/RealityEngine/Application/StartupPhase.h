#pragma once

#include <cstdint>

namespace reality::engine
{

// What PipelineStartup is waiting for. Always in this order.
enum class StartupPhase : std::uint8_t
{
    Required, // The pipelines without which there is no image. In every mode.
    Predicted, // Those in use and those of the pipeline set of the game. Only with rendercore::PipelineCreationMode::Precompile.
    Done // The game runs.
};

} // namespace reality::engine
