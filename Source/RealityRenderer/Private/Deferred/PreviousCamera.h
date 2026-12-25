#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::renderer
{

// The camera of the previous frame, which SceneRenderer keeps for the velocity.
struct PreviousCamera
{
    glm::mat4 viewProjection{1.0f}; // Relative to origin, without jitter.
    glm::dvec3 origin{0.0}; // World position of the camera.
};

} // namespace reality::renderer
