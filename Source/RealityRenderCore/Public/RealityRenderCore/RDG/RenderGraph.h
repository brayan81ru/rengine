#pragma once

#include <RealityRenderCore/RDG/RdgAccelStructId.h>
#include <RealityRenderCore/RDG/RdgBufferDesc.h>
#include <RealityRenderCore/RDG/RdgBufferId.h>
#include <RealityRenderCore/RDG/RdgColorAttachment.h>
#include <RealityRenderCore/RDG/RdgExternalStates.h>
#include <RealityRenderCore/RDG/RdgPass.h>
#include <RealityRenderCore/RDG/RdgPassBuilder.h>
#include <RealityRenderCore/RDG/RdgPassId.h>
#include <RealityRenderCore/RDG/RdgPassKind.h>
#include <RealityRenderCore/RDG/RdgResource.h>
#include <RealityRenderCore/RDG/RdgResourceAccess.h>
#include <RealityRenderCore/RDG/RdgTextureDesc.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>

#include <nvrhi/nvrhi.h>

#include <span>
#include <vector>

namespace reality::rendercore
{

// The declaration of a frame: which passes there are and what each one reads and writes. It only stores
// data: RdgCompiler decides what runs, and RdgExecutor records it.
//
// Sources: the setup, compile and execute phases and the virtual resources come from Yuriy O'Donnell,
// "FrameGraph: Extensible Rendering Architecture in Frostbite", GDC 2017. Declaring passes in order over
// handles that do not change with each write, and importing external resources, from the Render Dependency
// Graph of Unreal Engine.
//
//   graph.Reset();
//   const RdgTextureId lit = graph.CreateTexture("Lit", litDesc);
//   const RdgTextureId screen = graph.ImportTexture("Screen", *swapchain.GetBackBuffer());
//   graph.AddPass("Lighting", RdgPassKind::Raster)
//       .Color({.texture = lit, .load = RdgLoad::Discard})
//       .Execute([this](const RdgPassContext& context) { DrawLighting(context); });
//   graph.AddPass("Tonemap", RdgPassKind::Raster)
//       .Read(lit, RdgAccess::PixelShaderRead)
//       .Color({.texture = screen, .load = RdgLoad::Discard})
//       .Execute([this, lit](const RdgPassContext& context) { DrawTonemap(context, lit); });
//   compiler.Compile(graph, RdgCompileOptions::FromCVars(), compiled);
//   executor.Execute(graph, compiled, commandList);
//
// Order: a pass sees what the passes declared before it wrote, and nothing of the later ones. So the
// declaration order is always valid, and there can be no cycles.
//
// Data that survives the frame, such as the history of temporal effects, is an imported resource.
//
// Names: string literals, or anything else with static lifetime. They are not copied, and GPU timings use
// them some frames later.
//
// Ownership: whoever renders. Meant to be reused every frame: Reset keeps the memory, so once it has grown
// nothing is allocated.
// Lifetime: imported resources must live until the graph has been executed, and what the functions of the
// passes capture, until then or the next Reset.
// Threads: one at a time. The one that records the frame: the Render Thread, where there is one (see
// RenderThread).
class RenderGraph
{
public:
    RenderGraph();
    ~RenderGraph();

    RenderGraph(const RenderGraph&) = delete;
    RenderGraph& operator=(const RenderGraph&) = delete;

    // Removes everything. All the ids become invalid.
    void Reset();

    // A resource that lives only between its first and last use, and may share memory with others. Its
    // contents are undefined until a pass writes it.
    [[nodiscard]] RdgTextureId CreateTexture(const char* name, const RdgTextureDesc& desc);
    [[nodiscard]] RdgBufferId CreateBuffer(const char* name, const RdgBufferDesc& desc);

    // A resource that exists outside of the graph, with valid contents. The last ones written to it are
    // a result of the graph, so the passes that produce them are not culled. Each resource can be imported
    // only once (asserted).
    [[nodiscard]] RdgTextureId ImportTexture(const char* name, nvrhi::ITexture& texture,
                                             const RdgExternalStates& states = {});
    [[nodiscard]] RdgBufferId ImportBuffer(const char* name, nvrhi::IBuffer& buffer,
                                           const RdgExternalStates& states = {});

    // A TLAS (asserted), such as the one of rhi::Tlas. As with the other imports, the pass that builds it is not culled. It
    // has no external states because NVRHI always tracks them. The BLAS are not resources of the graph: see rhi::Tlas::Build.
    [[nodiscard]] RdgAccelStructId ImportAccelStruct(const char* name, nvrhi::rt::IAccelStruct& accelStruct);

    RdgPassBuilder AddPass(const char* name, RdgPassKind kind);

    // The declaration, for RdgCompiler and RdgExecutor. Valid until the graph changes. Indexed by the ids.
    std::span<const RdgPass> GetPasses() const noexcept { return m_passes; }
    std::span<const RdgResource> GetResources() const noexcept { return m_resources; }

    std::span<const RdgResourceAccess> GetAccesses(const RdgPass& pass) const noexcept
    {
        return std::span(m_accesses).subspan(pass.firstAccess, pass.accessCount);
    }

    std::span<const RdgColorAttachment> GetColorAttachments(const RdgPass& pass) const noexcept
    {
        return std::span(m_colorAttachments).subspan(pass.firstColor, pass.colorCount);
    }

private:
    friend class RdgPassBuilder;

    std::vector<RdgPass> m_passes;
    std::vector<RdgResource> m_resources;
    std::vector<RdgResourceAccess> m_accesses;          // Grouped by pass.
    std::vector<RdgColorAttachment> m_colorAttachments; // Grouped by pass.
};

} // namespace reality::rendercore
