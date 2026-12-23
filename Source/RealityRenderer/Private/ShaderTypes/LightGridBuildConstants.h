#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::renderer
{

// LightGridBuildConstants of Shaders/ForwardPlus/BuildLightGrid.hlsl, the push constants: what only whoever fills the
// grid needs.
struct LightGridBuildConstants
{
    glm::vec2 inverseExtent{1.0f}; // Of the image, in pixels.
};

static_assert(sizeof(LightGridBuildConstants) == 8);

} // namespace reality::renderer
