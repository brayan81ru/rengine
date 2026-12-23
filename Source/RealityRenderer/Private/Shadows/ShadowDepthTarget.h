#pragma once

#include "Shadows/TexelRect.h"

#include <RealityCore/Math/Glm.h>
#include <RealityRenderCore/RDG/RdgLoad.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>

#include <cstdint>

namespace reality::renderer
{

// Where ShadowDepthPass draws, and from which point of view.
struct ShadowDepthTarget
{
    rendercore::RdgTextureId texture = rendercore::RdgTextureId::Invalid; // ShadowMaps::kFormat.
    std::uint32_t slice = 0;

    // The part of the slice that is drawn: the viewport and the scissor. Empty: all of it. A tile of ShadowAtlas.
    TexelRect rect;

    // Clear, to 0, or Keep. With a rect, Clear only clears it: the pass keeps the rest of the slice and draws a triangle at
    // depth 0 with ComparisonFunc::Always, because NVRHI can only clear whole slices.
    rendercore::RdgLoad load = rendercore::RdgLoad::Clear;
    glm::mat4 viewProjection{1.0f}; // From the space relative to the camera of the frame. Reversed depth.
};

} // namespace reality::renderer
