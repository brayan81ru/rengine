#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::renderer
{

// ShadowCeilingConstants of Shaders/Shadows/ShadowCeiling.hlsl, push constants. See ShadowCeilingPass.
struct ShadowCeilingConstants
{
    glm::uvec2 firstTile{0};
    float inverseResolution = 1.0f; // Of the maps.
};

static_assert(sizeof(ShadowCeilingConstants) == 12);

} // namespace reality::renderer
