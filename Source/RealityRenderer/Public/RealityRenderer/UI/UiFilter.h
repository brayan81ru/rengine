#pragma once

#include <cstdint>

namespace reality::renderer
{

// How the texture of a sprite is sampled. The texture does not repeat with either.
enum class UiFilter : std::uint8_t
{
    Linear, // Trilinear.
    Nearest, // For pixel art.

    Count
};

} // namespace reality::renderer
