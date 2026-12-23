#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityRenderCore/RDG/RdgLoad.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>

#include <cstdint>

namespace reality::renderer
{

// Where ShadowDepthPass draws, and from which point of view. The Ticket 9.5 adds the rectangle of a tile of its atlas.
struct ShadowDepthTarget
{
    rendercore::RdgTextureId texture = rendercore::RdgTextureId::Invalid; // ShadowMaps::kFormat.
    std::uint32_t slice = 0;
    rendercore::RdgLoad load = rendercore::RdgLoad::Clear; // Clear, to 0, or Keep.
    glm::mat4 viewProjection{1.0f}; // From the space relative to the camera of the frame. Reversed depth.
};

} // namespace reality::renderer
