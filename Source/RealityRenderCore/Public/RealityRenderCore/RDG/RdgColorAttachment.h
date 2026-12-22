#pragma once

#include <RealityRenderCore/RDG/RdgLoad.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>

namespace reality::rendercore
{

// A render target of a raster pass. One mip level, and one or more layers.
struct RdgColorAttachment
{
    RdgTextureId texture = RdgTextureId::Invalid;
    RdgLoad load = RdgLoad::Keep;
    nvrhi::Color clearColor{}; // For Clear. Integer formats use only r, converted to an unsigned integer.
    std::uint32_t mipLevel = 0;
    std::uint32_t firstSlice = 0;
    std::uint32_t sliceCount = 1;
    nvrhi::Format format = nvrhi::Format::UNKNOWN; // UNKNOWN: the one of the texture.
};

} // namespace reality::rendercore
