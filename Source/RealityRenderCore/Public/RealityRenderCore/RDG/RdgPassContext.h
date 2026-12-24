#pragma once

#include <RealityRenderCore/RDG/RdgAccelStructId.h>
#include <RealityRenderCore/RDG/RdgBufferId.h>
#include <RealityRenderCore/RDG/RdgPassId.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>

#include <span>

namespace nvrhi
{
class IBuffer;
class ICommandList;
class IFramebuffer;
class ITexture;
namespace rt
{
class IAccelStruct;
}
}

namespace reality::rendercore
{

class RenderGraph;
struct TransientResource;

// What the function of a pass needs to record its commands.
//
// The declared resources are already in their states, and the automatic barriers of NVRHI are off (except
// with RdgPassFlags::AutomaticBarriers). So:
// - A pass that uses the same UAV in several dispatches that depend on each other separates them with
//   setTextureState or setBufferState, UnorderedAccess, and commitBarriers. For textures, one subresource at
//   a time: over a range, NVRHI only puts the UAV to UAV barrier on the first one.
// - Raster passes only draw, to GetFramebuffer, and write volatile buffers and push constants. Dispatches,
//   copies, clears, barriers and writes to other buffers would end the render pass, which may be shared.
// - The state that the previous pass left in the command list is unknown: always set the whole of it.
//
// Lifetime: only during the call. Resources may be kept only through the command list.
// Threads: the one that executes the graph.
class RdgPassContext
{
public:
    // For RdgExecutor. transients: indexed as RenderGraph::GetResources, empty in imported resources and in
    // the ones nobody uses. framebuffer: null if the pass is not Raster.
    RdgPassContext(nvrhi::ICommandList& commandList, const RenderGraph& graph, RdgPassId pass,
                   std::span<const TransientResource> transients, nvrhi::IFramebuffer* framebuffer) noexcept;

    RdgPassContext(const RdgPassContext&) = delete;
    RdgPassContext& operator=(const RdgPassContext&) = delete;

    nvrhi::ICommandList& GetCommandList() const noexcept { return m_commandList; }

    // The pass must have declared the resource (asserted).
    nvrhi::ITexture& GetTexture(RdgTextureId texture) const;
    nvrhi::IBuffer& GetBuffer(RdgBufferId buffer) const;
    nvrhi::rt::IAccelStruct& GetAccelStruct(RdgAccelStructId accelStruct) const;

    // Raster passes only (asserted). Its getFramebufferInfo has the size, and the formats that pipelines need.
    nvrhi::IFramebuffer& GetFramebuffer() const;

private:
    nvrhi::ICommandList& m_commandList;
    const RenderGraph& m_graph;
    std::span<const TransientResource> m_transients;
    nvrhi::IFramebuffer* m_framebuffer;
    RdgPassId m_pass;
};

} // namespace reality::rendercore
