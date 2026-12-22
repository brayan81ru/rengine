#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::renderer
{

// A CameraProxy in float, for things relative to its position. See RelativeScene.
struct RelativeCamera
{
    glm::dvec3 origin{0.0}; // World position of the camera: the zero of the relative space.

    glm::mat4 view{1.0f}; // Relative to view. Only the inverse rotation: the camera is at the origin.
    glm::mat4 projection{1.0f}; // The one of CameraProxy.
    glm::mat4 viewProjection{1.0f}; // Relative to clip.

    // core::Exposure::ToExposure of the camera. As Filament, the lights are multiplied by it before shading, so that
    // their products fit in 16-bit floats.
    float exposure = 1.0f;
};

} // namespace reality::renderer
