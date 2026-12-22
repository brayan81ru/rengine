#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityRHI/Platform/Extent2D.h>

namespace reality::renderer
{

// The camera of a frame, as the Render Thread sees it. See SceneProxy.
struct CameraProxy
{
    glm::dvec3 position{0.0}; // World space.
    glm::dquat rotation = glm::dquat::wxyz(1.0, 0.0, 0.0, 0.0); // Normalized. It looks along its -Z.

    // View to clip, for the proportions of extent. Reversed and infinite depth: 1 at the near plane, 0 at infinity.
    glm::mat4 projection{1.0f};
    float nearPlane = 0.1f; // Meters. depth = nearPlane / distance along the view direction.

    // Exposure of the camera, see core::Exposure.
    float ev100 = 0.0f;

    rhi::Extent2D extent; // Of the image, in pixels. Not empty.
};

} // namespace reality::renderer
