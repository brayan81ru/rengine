#pragma once

#include <cstdint>

namespace reality::renderer
{

// JumpFloodConstants of Shaders/Outline/JumpFlood.hlsl, push constants. See ViewConstants.
struct JumpFloodConstants
{
    std::int32_t step = 1; // Pixels between the texel and its eight neighbors.
};

static_assert(sizeof(JumpFloodConstants) == 4);

} // namespace reality::renderer
