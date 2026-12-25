#include "Deferred/DeferredGeometry.h"

#include "Deferred/GBuffer.h"
#include "Deferred/IndirectMeshPass.h"
#include "GpuScene/SceneBufferIds.h"
#include "Material/MaterialProgram.h"
#include "Material/ProgramStatus.h"
#include "RendererContext.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Material/ShaderBaseDesc.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>

#include <algorithm>
#include <cstddef>
#include <utility>

namespace reality::renderer
{

DeferredGeometry::DeferredGeometry(const RendererContext& context, const SceneBindings& bindings) noexcept
    : m_context(context)
    , m_bindings(bindings)
{
}

std::unique_ptr<DeferredGeometry> DeferredGeometry::Create(const RendererContext& context,
                                                           const SceneBindings& bindings)
{
    std::unique_ptr<DeferredGeometry> geometry(new DeferredGeometry(context, bindings));
    geometry->m_depthPipelines.instanceLayout = IndirectMeshPass::CreateLayout(context, false);
    geometry->m_depthPipelines.clusterLayout = IndirectMeshPass::CreateLayout(context, true);
    geometry->m_gbufferPipelines = geometry->m_depthPipelines;
    return geometry->m_depthPipelines.instanceLayout && geometry->m_depthPipelines.clusterLayout ? std::move(geometry)
                                                                                                 : nullptr;
}

void DeferredGeometry::AddProgram(MaterialProgramId id, const MaterialProgram& program, rendercore::PipelineUrgency urgency)
{
    REALITY_ASSERT(static_cast<std::size_t>(id) == m_depthPipelines.programs.size());
    MeshPipelineSet& depthPipelines = m_depthPipelines.programs.emplace_back();
    MeshPipelineSet& gbufferPipelines = m_gbufferPipelines.programs.emplace_back();
    for (const bool isMasked : {false, true})
    {
        for (const bool isTwoSided : {false, true})
        {
            for (const bool isMirrored : {false, true})
            {
                const MeshPipelineVariant variant{isMasked, isTwoSided, isMirrored};
                MeshPipelineDesc depth = IndirectMeshPass::MakeDepthDesc(variant, program);
                depth.framebufferInfo.setDepthFormat(GBuffer::kDepthFormat);
                IndirectMeshPass::RequestPipelines(m_context, m_bindings, m_depthPipelines, depth, urgency,
                                                   depthPipelines);

                MeshPipelineDesc gbuffer;
                gbuffer.variant = variant;
                gbuffer.vertexShader = program.shaderBase->m_vertexShader;
                gbuffer.pixelShader =
                    rendercore::ShaderKey{program.shader, "gbufferPS", nvrhi::ShaderType::Pixel, program.options};
                gbuffer.renderState.depthStencilState.depthTestEnable = true;
                gbuffer.renderState.depthStencilState.depthWriteEnable = false;
                // Where a masked material was discarded, the depth is that of what is behind, which GreaterOrEqual
                // accepts: the hole would be drawn. Equal is what discards without discarding again. In the rest,
                // where every pixel wrote its depth, both are the same.
                gbuffer.renderState.depthStencilState.depthFunc =
                    isMasked ? nvrhi::ComparisonFunc::Equal : nvrhi::ComparisonFunc::GreaterOrEqual;
                gbuffer.framebufferInfo = GBuffer::GetFramebufferInfo();
                IndirectMeshPass::RequestPipelines(m_context, m_bindings, m_gbufferPipelines, gbuffer, urgency,
                                                   gbufferPipelines);
            }
        }
    }
}

rendercore::PipelineStatus DeferredGeometry::GetProgramStatus(MaterialProgramId id) const
{
    const auto place = static_cast<std::size_t>(id);
    return ProgramStatus::Combine(IndirectMeshPass::GetStatus(m_context, m_depthPipelines.programs[place]),
                                  IndirectMeshPass::GetStatus(m_context, m_gbufferPipelines.programs[place]));
}

rendercore::PipelineStatus DeferredGeometry::GetMeshletStatus(MaterialProgramId id) const
{
    const auto place = static_cast<std::size_t>(id);
    return ProgramStatus::Combine(IndirectMeshPass::GetMeshletStatus(m_context, m_depthPipelines.programs[place]),
                                  IndirectMeshPass::GetMeshletStatus(m_context, m_gbufferPipelines.programs[place]));
}

void DeferredGeometry::RaiseProgram(MaterialProgramId id, rendercore::PipelineUrgency urgency)
{
    const auto place = static_cast<std::size_t>(id);
    IndirectMeshPass::RaisePipelines(m_context, m_depthPipelines.programs[place], urgency);
    IndirectMeshPass::RaisePipelines(m_context, m_gbufferPipelines.programs[place], urgency);
}

void DeferredGeometry::AddDepthPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer,
                                    const MaterialPrograms& programs, const GpuScene& scene, const MeshTables& meshes,
                                    const SceneBufferIds& sceneBuffers, const SceneDrawLists& lists, bool isFirst)
{
    using rendercore::RdgLoad;
    const auto addPass = [&](const char* name, const SceneDrawLists& part, RdgLoad load, rendercore::RdgPassFlags flags) {
        rendercore::RdgPassBuilder pass = graph.AddPass(name, rendercore::RdgPassKind::Raster);
        pass.Flags(flags);
        IndirectMeshPass::DeclareReads(pass, sceneBuffers, part);
        pass.Depth({.texture = gbuffer.depth, .load = load, .clearDepth = 0.0f});
        pass.Execute([this, &programs, &scene, &meshes, part](const rendercore::RdgPassContext& context) {
            IndirectMeshPass::Draw(context, m_context, m_bindings, m_depthPipelines, programs, scene, meshes, part);
        });
    };
    if (isFirst || lists.HasInstances())
    {
        addPass(isFirst ? "DepthPrepass" : "DepthPrepass.Second", lists.GetInstances(),
                isFirst ? RdgLoad::Clear : RdgLoad::Keep, rendercore::RdgPassFlags::None);
    }
    if (lists.HasClusters())
    {
        addPass(isFirst ? "DepthPrepass.Clusters" : "DepthPrepass.SecondClusters", lists.GetClusters(), RdgLoad::Keep,
                lists.GetClusterPassFlags());
    }
}

void DeferredGeometry::AddGBufferPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer,
                                      const MaterialPrograms& programs, const GpuScene& scene,
                                      const MeshTables& meshes, const SceneBufferIds& sceneBuffers,
                                      std::span<const SceneDrawLists> phases)
{
    using rendercore::RdgLoad;
    REALITY_ASSERT(phases.size() <= m_gbufferPhases.size());
    m_gbufferPhases = {};
    std::ranges::copy(phases.first(std::min(phases.size(), m_gbufferPhases.size())), m_gbufferPhases.begin());

    // The first one clears, also if it draws nothing.
    const auto addPass = [&](const char* name, bool isOfClusters, rendercore::RdgPassFlags flags) {
        rendercore::RdgPassBuilder pass = graph.AddPass(name, rendercore::RdgPassKind::Raster);
        pass.Flags(flags);
        for (const SceneDrawLists& lists : m_gbufferPhases)
        {
            IndirectMeshPass::DeclareReads(pass, sceneBuffers, isOfClusters ? lists.GetClusters() : lists.GetInstances());
        }
        const RdgLoad load = isOfClusters ? RdgLoad::Keep : RdgLoad::Discard;
        pass.Color({.texture = gbuffer.baseColor, .load = load});
        pass.Color({.texture = gbuffer.normal, .load = load});
        pass.Color({.texture = gbuffer.surface, .load = load});
        pass.Color({.texture = gbuffer.sceneColor,
                    .load = isOfClusters ? RdgLoad::Keep : RdgLoad::Clear,
                    .clearColor = nvrhi::Color(0.0f)});
        pass.Color({.texture = gbuffer.velocity, .load = load});
        pass.Depth({.texture = gbuffer.depth, .load = RdgLoad::Keep, .isReadOnly = true});
        pass.Execute([this, &programs, &scene, &meshes, isOfClusters](const rendercore::RdgPassContext& context) {
            for (const SceneDrawLists& lists : m_gbufferPhases)
            {
                IndirectMeshPass::Draw(context, m_context, m_bindings, m_gbufferPipelines, programs, scene, meshes,
                                       isOfClusters ? lists.GetClusters() : lists.GetInstances());
            }
        });
    };
    addPass("GBuffer", false, rendercore::RdgPassFlags::None);
    const auto withClusters = std::ranges::find_if(m_gbufferPhases, &SceneDrawLists::HasClusters);
    if (withClusters != m_gbufferPhases.end())
    {
        addPass("GBuffer.Clusters", true, withClusters->GetClusterPassFlags());
    }
}

} // namespace reality::renderer
