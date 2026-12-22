#pragma once

#include <cstdint>

namespace reality::rendercore
{

// State of a pipeline of PipelineLibrary.
enum class PipelineStatus : std::uint8_t
{
    Pending, // Not created yet. Only possible with creation in background (Ticket 3.6).
    Ready,
    Failed // Forever. The reason was logged.
};

} // namespace reality::rendercore
