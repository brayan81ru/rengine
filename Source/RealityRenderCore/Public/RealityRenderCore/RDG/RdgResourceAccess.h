#pragma once

#include <RealityRenderCore/RDG/RdgAccess.h>
#include <RealityRenderCore/RDG/RdgLoad.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>

namespace reality::rendercore
{

// One use of a resource by a pass. Attachments have one too.
struct RdgResourceAccess
{
    std::uint32_t resource = 0; // Index in RenderGraph::GetResources.
    RdgAccess access = RdgAccess::ShaderRead;
    RdgLoad load = RdgLoad::Keep; // Keep in reads.
    // Resolved against the texture: no AllMipLevels nor AllArraySlices. Unused in buffers, which are
    // tracked whole.
    nvrhi::TextureSubresourceSet subresources;
};

} // namespace reality::rendercore
