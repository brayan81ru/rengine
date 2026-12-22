#include "Environment/DfgLut.h"

#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"

#include <RealityCore/Log/Log.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>

namespace reality::renderer
{
namespace
{

constexpr std::uint32_t kGroupSize = 8; // Of Shaders/Environment/DfgLut.hlsl.
static_assert(DfgLut::kSize % kGroupSize == 0);

} // namespace

DfgLut::DfgLut(const RendererContext& context) noexcept
    : m_context(context)
{
}

std::unique_ptr<DfgLut> DfgLut::Create(const RendererContext& context)
{
    std::unique_ptr<DfgLut> lut(new DfgLut(context));

    nvrhi::TextureDesc texture;
    texture.width = kSize;
    texture.height = kSize;
    texture.format = kFormat;
    texture.isUAV = true;
    texture.debugName = "DfgLut";
    texture.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    lut->m_texture = GpuFactory::CreateTexture(context.device, texture);

    nvrhi::BindingLayoutDesc layout;
    layout.visibility = nvrhi::ShaderType::Compute;
    layout.addItem(nvrhi::BindingLayoutItem::Texture_UAV(0));
    lut->m_layout = GpuFactory::CreateLayout(context.device, layout);
    if (!lut->m_texture || !lut->m_layout)
    {
        return nullptr;
    }

    nvrhi::BindingSetDesc set;
    set.addItem(nvrhi::BindingSetItem::Texture_UAV(0, lut->m_texture));
    lut->m_set = GpuFactory::CreateSet(context.device, set, *lut->m_layout);
    if (!lut->m_set)
    {
        return nullptr;
    }

    rendercore::ComputePipelineRequest request;
    request.shader = {"Environment/DfgLut", "mainCS", nvrhi::ShaderType::Compute, {}};
    request.bindingLayouts.push_back(lut->m_layout);
    lut->m_pipeline = context.pipelines.RequestNow(request);
    if (context.pipelines.GetStatus(lut->m_pipeline) != rendercore::PipelineStatus::Ready)
    {
        REALITY_LOG(LogRenderer, Error, "The pipeline of the DFG table could not be created");
        return nullptr;
    }
    return lut;
}

rendercore::RdgTextureId DfgLut::AddToGraph(rendercore::RenderGraph& graph)
{
    const rendercore::RdgTextureId id = graph.ImportTexture("DfgLut", *m_texture);
    if (m_isFilled)
    {
        return id;
    }
    rendercore::RdgPassBuilder pass = graph.AddPass("DfgLut", rendercore::RdgPassKind::Compute);
    pass.Write(id, rendercore::RdgAccess::Uav, rendercore::RdgLoad::Discard);
    pass.Execute([this](const rendercore::RdgPassContext& context) {
        nvrhi::IComputePipeline* const pipeline = m_context.pipelines.Get(m_pipeline);
        if (pipeline == nullptr)
        {
            return;
        }
        nvrhi::ComputeState state;
        state.pipeline = pipeline;
        state.bindings.push_back(m_set);
        nvrhi::ICommandList& commands = context.GetCommandList();
        commands.setComputeState(state);
        commands.dispatch(kSize / kGroupSize, kSize / kGroupSize);
        m_isFilled = true;
    });
    return id;
}

} // namespace reality::renderer
