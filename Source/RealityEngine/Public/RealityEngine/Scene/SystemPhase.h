#pragma once

#include <cstddef>
#include <cstdint>

namespace reality::engine
{

// Moment of the frame at which a system runs. The phases run in the order of their values.
enum class SystemPhase : std::uint8_t
{
    PreUpdate = 0, // Takes what comes from outside: input, results of other threads.
    Update, // The game.
    PostUpdate, // What depends on where the game left things, such as a camera that follows a character.
    PreRender, // The world transforms are up to date. Prepares data for the renderer.

    Count, // Not a phase.
};

inline constexpr std::size_t kSystemPhaseCount = static_cast<std::size_t>(SystemPhase::Count);

} // namespace reality::engine
