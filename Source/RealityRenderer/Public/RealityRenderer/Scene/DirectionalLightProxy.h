#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::renderer
{

// A directional light, as the Render Thread sees it. See SceneProxy. It has no position, so nothing to convert.
struct DirectionalLightProxy
{
    glm::vec3 direction{0.0f, -1.0f, 0.0f}; // In which the light travels, world space, normalized.
    glm::vec3 color{1.0f}; // Linear, with the primaries of sRGB.
    float illuminance = 0.0f; // Lux, perpendicular to the direction. Without the exposure.
    float angularRadius = 0.0f; // Radians.
};

} // namespace reality::renderer
