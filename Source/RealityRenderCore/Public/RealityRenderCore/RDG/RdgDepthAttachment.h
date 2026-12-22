#pragma once

#include <RealityRenderCore/RDG/RdgLoad.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>

#include <cstdint>

namespace reality::rendercore
{

// The depth and stencil target of a raster pass. Both aspects share load: they are not tracked apart.
struct RdgDepthAttachment
{
    RdgTextureId texture = RdgTextureId::Invalid;
    RdgLoad load = RdgLoad::Keep;
    float clearDepth = 0.0f; // For Clear. The value of the far plane depends on the projection in use.
    std::uint8_t clearStencil = 0;
    // Only tests. Requires Keep (asserted). The same pass may also read the texture in its shaders.
    bool isReadOnly = false;
    std::uint32_t mipLevel = 0;
    std::uint32_t firstSlice = 0;
    std::uint32_t sliceCount = 1;
};

} // namespace reality::rendercore
