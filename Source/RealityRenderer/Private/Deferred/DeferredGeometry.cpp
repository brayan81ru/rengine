#include "Deferred/DeferredGeometry.h"

#include "Deferred/GBuffer.h"
#include "Deferred/IndirectMeshPass.h"
#include "GpuScene/SceneBufferIds.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>

#include <algorithm>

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
    geometry->m_instanceLayout = IndirectMeshPass::CreateLayout(context, false);
    geometry->m_clusterLayout = IndirectMeshPass::CreateLayout(context, true);
    if (!geometry->m_instanceLayout || !geometry->m_clusterLayout)
    {
        return nullptr;
    }
    bool isReady = true;
    for (const bool isMasked : {false, true})
    {
        for (const bool isTwoSided : {false, true})
        {
            for (const bool isMirrored : {false, true})
            {
                const MeshPipelineVariant variant{isMasked, isTwoSided, isMirrored};
                MeshPipelineDesc depth = IndirectMeshPass::MakeDepthDesc(variant);
                depth.framebufferInfo.setDepthFormat(GBuffer::kDepthFormat);
                isReady = IndirectMeshPass::CreatePipelines(context, bindings, geometry->m_instanceLayout,
                                                            geometry->m_clusterLayout, depth,
                                                            geometry->m_depthPipelines)
                    && isReady;

                MeshPipelineDesc gbuffer;
                gbuffer.variant = variant;
                gbuffer.pixelShader =
                    rendercore::ShaderKey{"GBuffer/Mesh", "gbufferPS", nvrhi::ShaderType::Pixel, {}};
                gbuffer.renderState.depthStencilState.depthTestEnable = true;
                gbuffer.renderState.depthStencilState.depthWriteEnable = false;
                // Where a masked material was discarded, the depth is that of what is behind, which GreaterOrEqual
                // accepts: the hole would be drawn. Equal is what discards without discarding again. In the rest,
                // where every pixel wrote its depth, both are the same.
                gbuffer.renderState.depthStencilState.depthFunc =
                    isMasked ? nvrhi::ComparisonFunc::Equal : nvrhi::ComparisonFunc::GreaterOrEqual;
                gbuffer.framebufferInfo = GBuffer::GetFramebufferInfo();
                isReady = IndirectMeshPass::CreatePipelines(context, bindings, geometry->m_instanceLayout,
                                                            geometry->m_clusterLayout, gbuffer,
                                                            geometry->m_gbufferPipelines)
                    && isReady;
            }
        }
    }
    if (!isReady)
    {
        REALITY_LOG(LogRenderer, Error, "The pipelines of the geometry passes could not be created");
        return nullptr;
    }
    return geometry;
}

void DeferredGeometry::AddDepthPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const GpuScene& scene,
                                    const MeshTables& meshes, const SceneBufferIds& sceneBuffers,
                                    const SceneDrawLists& lists, bool isFirst)
{
    using rendercore::RdgLoad;
    const auto addPass = [&](const char* name, const SceneDrawLists& part, RdgLoad load, rendercore::RdgPassFlags flags) {
        rendercore::RdgPassBuilder pass = graph.AddPass(name, rendercore::RdgPassKind::Raster);
        pass.Flags(flags);
        IndirectMeshPass::DeclareReads(pass, sceneBuffers, part);
        pass.Depth({.texture = gbuffer.depth, .load = load, .clearDepth = 0.0f});
        pass.Execute([this, &scene, &meshes, part](const rendercore::RdgPassContext& context) {
            IndirectMeshPass::Draw(context, m_context, m_bindings, m_instanceLayout, m_clusterLayout, m_depthPipelines,
                                   scene, meshes, part);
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

void DeferredGeometry::AddGBufferPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const GpuScene& scene,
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
        pass.Depth({.texture = gbuffer.depth, .load = RdgLoad::Keep, .isReadOnly = true});
        pass.Execute([this, &scene, &meshes, isOfClusters](const rendercore::RdgPassContext& context) {
            for (const SceneDrawLists& lists : m_gbufferPhases)
            {
                IndirectMeshPass::Draw(context, m_context, m_bindings, m_instanceLayout, m_clusterLayout,
                                       m_gbufferPipelines, scene, meshes,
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
