#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>

namespace reality::renderer
{

// A pyramid of depth, in the graph of a frame, and how to look something up in it. See HzbPass.
struct HzbView
{
    rendercore::RdgTextureId texture = rendercore::RdgTextureId::Invalid;

    // From the space relative to the camera of this frame, also if the depth is the one of the previous frame, to the clip
    // space of that depth.
    glm::mat4 viewProjection{1.0f};
    rhi::Extent2D depthExtent; // Of that depth, in pixels.

    bool IsValid() const noexcept { return texture != rendercore::RdgTextureId::Invalid; }
};

} // namespace reality::renderer
