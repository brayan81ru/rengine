#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// LightGridConstants of Shaders/ForwardPlus/LightGrid.hlsli, a constant buffer. Ticket 7.6. See ViewConstants, and
// LightGridLayout, which fills the shape of the grid.
struct LightGridConstants
{
    glm::mat4 view{1.0f}; // RelativeCamera::view, by columns.
    // Position in view space of a point of the screen at distance d: ((ndc + zw) * xy * d, -d). From the projection.
    glm::vec4 clipToView{1.0f, 1.0f, 0.0f, 0.0f};

    glm::uvec3 gridSize{1}; // Cells. The third one, along the view direction.
    std::uint32_t tileSize = 64; // Pixels.

    // slice = clamp(floor(log2(distance) * sliceScale + sliceBias), 0, gridSize.z - 1), of the distance along the view
    // direction.
    float sliceScale = 0.0f;
    float sliceBias = 0.0f;
    std::uint32_t lightCount = 0; // Of PunctualLightData.
    std::uint32_t wordsPerCell = 0; // ceil(lightCount / 32).
};

static_assert(sizeof(LightGridConstants) == 112);

} // namespace reality::renderer
