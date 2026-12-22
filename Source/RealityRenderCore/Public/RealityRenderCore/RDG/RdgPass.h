#pragma once

#include <RealityRenderCore/RDG/RdgDepthAttachment.h>
#include <RealityRenderCore/RDG/RdgPassFlags.h>
#include <RealityRenderCore/RDG/RdgPassFunction.h>
#include <RealityRenderCore/RDG/RdgPassKind.h>

#include <cstdint>

namespace reality::rendercore
{

// A declared pass. Its accesses and color attachments are contiguous ranges of the arrays of the graph; see
// RenderGraph::GetAccesses and GetColorAttachments.
struct RdgPass
{
    const char* name = ""; // Static lifetime.
    RdgPassKind kind = RdgPassKind::Raster;
    RdgPassFlags flags = RdgPassFlags::None;

    std::uint32_t firstAccess = 0;
    std::uint32_t accessCount = 0;
    std::uint32_t firstColor = 0;
    std::uint32_t colorCount = 0;
    RdgDepthAttachment depth; // Without a depth target, its texture is Invalid.

    RdgPassFunction function; // Empty if there is nothing to record besides the clears.
};

} // namespace reality::rendercore
