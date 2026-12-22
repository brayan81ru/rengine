#pragma once

#include <RealityRenderer/UI/UiQuadKind.h>

#include <cstdint>

namespace reality::renderer
{

// Quads in a row that one draw can paint. See UiDrawList.
struct UiBatch
{
    UiQuadKind kind = UiQuadKind::Sprite;
    std::uint32_t firstQuad = 0;
    std::uint32_t quadCount = 0;
};

} // namespace reality::renderer
