#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// A UiQuad: UiQuadData of Shaders/Core_UI/Ui.hlsli, an element of a structured buffer. See ViewConstants.
struct UiQuadData
{
    glm::vec4 rect{0.0f}; // Pixels: xy top left, zw size.
    glm::vec4 uv{0.0f, 0.0f, 1.0f, 1.0f}; // The same, in texture coordinates.
    glm::vec4 clip{0.0f}; // Pixels: xy top left, zw bottom right.
    glm::vec4 color{1.0f}; // Linear, not premultiplied.
    float rotation = 0.0f; // Radians, clockwise on the screen.
    std::uint32_t texture = 0; // rhi::BindlessTextureIndex, 2D. Invalid, 0: white.
    float distanceRange = 0.0f; // Pixels. Text only.
    std::uint32_t filter = 0; // UiFilter. Sprites only.
};

static_assert(sizeof(UiQuadData) == 80);

} // namespace reality::renderer
