#pragma once

#include <RealityRenderCore/RDG/RdgAccelStructId.h>
#include <RealityRenderCore/RDG/RdgAccess.h>
#include <RealityRenderCore/RDG/RdgBufferId.h>
#include <RealityRenderCore/RDG/RdgColorAttachment.h>
#include <RealityRenderCore/RDG/RdgDepthAttachment.h>
#include <RealityRenderCore/RDG/RdgLoad.h>
#include <RealityRenderCore/RDG/RdgPassFlags.h>
#include <RealityRenderCore/RDG/RdgPassFunction.h>
#include <RealityRenderCore/RDG/RdgPassId.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>

#include <nvrhi/nvrhi.h>

#include <utility>

namespace reality::rendercore
{

class RenderGraph;

// Declares what a pass uses. Returned by RenderGraph::AddPass, where there is an example.
//
// Everything that the pass touches and may change of state during the frame must be declared. What always
// stays in one state (assets, volatile constant buffers) is used without declaring it.
//
// Within a pass, one subresource, or one buffer, may have several reads if RdgAccessRules can combine them,
// or a single write and nothing else (asserted). Different subresources of a texture are independent: a pass
// may read one mip level and write the next one.
//
// Lifetime: until the next AddPass or Reset of its graph: it writes at the end of its arrays. Using it after
// that is asserted, except after a Reset followed by enough AddPass to reuse its index.
// Threads: the one that declares the graph.
class RdgPassBuilder
{
public:
    RdgPassBuilder& Read(RdgTextureId texture, RdgAccess access = RdgAccess::ShaderRead,
                         nvrhi::TextureSubresourceSet subresources = nvrhi::AllSubresources);
    RdgPassBuilder& Read(RdgBufferId buffer, RdgAccess access = RdgAccess::ShaderRead);

    // load must be Keep or Discard (asserted).
    RdgPassBuilder& Write(RdgTextureId texture, RdgAccess access, RdgLoad load,
                          nvrhi::TextureSubresourceSet subresources = nvrhi::AllSubresources);
    RdgPassBuilder& Write(RdgBufferId buffer, RdgAccess access, RdgLoad load);

    // To trace against it, only in compute and ray tracing shaders, so in Compute passes (asserted).
    RdgPassBuilder& Read(RdgAccelStructId accelStruct);

    // To build it, in Compute passes (asserted). It always replaces the previous contents.
    RdgPassBuilder& Write(RdgAccelStructId accelStruct);

    // Raster passes only (asserted). The order of the calls to Color is the one of SV_Target. All the
    // attachments must have the same size and number of layers and samples (asserted).
    RdgPassBuilder& Color(const RdgColorAttachment& attachment);
    RdgPassBuilder& Depth(const RdgDepthAttachment& attachment);

    // Adds flags to the ones it has.
    RdgPassBuilder& Flags(RdgPassFlags flags);

    // The commands of the pass, a void(const RdgPassContext&). It is called only if the pass is not culled,
    // during RdgExecutor::Execute. At most once for each pass (asserted). It must not throw.
    template <class F>
    void Execute(F&& function)
    {
        SetFunction(RdgPassFunction(std::forward<F>(function)));
    }

    RdgPassId GetId() const noexcept { return m_pass; }

private:
    friend class RenderGraph;

    RdgPassBuilder(RenderGraph& graph, RdgPassId pass) noexcept
        : m_graph(&graph)
        , m_pass(pass)
    {
    }

    void SetFunction(RdgPassFunction function);

    RenderGraph* m_graph;
    RdgPassId m_pass;
};

} // namespace reality::rendercore
