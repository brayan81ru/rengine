#pragma once

#include <cstddef>
#include <cstdint>

namespace reality::rendercore
{

// Which pipeline is created first. From the most to the least urgent. A pipeline has the most urgent one that anybody asked
// for, and it only rises.
enum class PipelineUrgency : std::uint8_t
{
    // Without it there is no image and nothing replaces it: the fixed passes, and the fallbacks. No frame of the game starts
    // until all of them are ready, whatever the PipelineCreationMode.
    Required,
    // Something of the scene uses it now. Meanwhile there is a fallback, another technique, or nothing is drawn.
    InUse,
    // It will probably be used: the materials of the game that have not appeared yet.
    Predicted,

    Count
};

inline constexpr std::size_t kPipelineUrgencyCount = static_cast<std::size_t>(PipelineUrgency::Count);

} // namespace reality::rendercore
