#include "Shadows/ShadowCeilingPass.h"

#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/ShadowCeilingConstants.h"
#include "Shadows/CascadeSettings.h"
#include "Shadows/TexelRect.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <ShaderLayouts/Shadows/ShadowCeiling.h>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::Shadows::ShadowCeiling::ShadowCeilingConstants::Matches<ShadowCeilingConstants>());
static_assert(CascadeSettings::kMinResolution % ShadowCeilingPass::kTileTexels == 0);

// The bindings of Shaders/Shadows/ShadowCeiling.hlsl.
constexpr std::uint32_t kMapsSlot = 0;
constexpr std::uint32_t kSamplerSlot = 1;
constexpr std::uint32_t kOutputSlot = 2;
constexpr std::uint32_t kPushConstantsSlot = 3;

constexpr std::uint32_t DivideUp(std::uint32_t value, std::uint32_t divisor) noexcept
{
    return (value + divisor - 1) / divisor;
}

} // namespace

ShadowCeilingPass::ShadowCeilingPass(const RendererContext& context) noexcept
    : m_context(context)
{
}

std::unique_ptr<ShadowCeilingPass> ShadowCeilingPass::Create(const RendererContext& context)
{
    std::unique_ptr<ShadowCeilingPass> pass(new ShadowCeilingPass(context));
    nvrhi::SamplerDesc sampler;
    sampler.setAllFilters(false);
    sampler.setAllAddressModes(nvrhi::SamplerAddressMode::Clamp);
    pass->m_pointClamp = context.samplers.Get(sampler);
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::Compute;
    desc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(kMapsSlot))
        .addItem(nvrhi::BindingLayoutItem::Sampler(kSamplerSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_UAV(kOutputSlot))
        .addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(ShadowCeilingConstants)));
    pass->m_layout = GpuFactory::CreateLayout(context.device, desc);
    if (!pass->m_pointClamp || !pass->m_layout)
    {
        return nullptr;
    }

    rendercore::ComputePipelineRequest request;
    request.shader = {"Shadows/ShadowCeiling", "mainCS", nvrhi::ShaderType::Compute, {}};
    request.bindingLayouts.push_back(pass->m_layout);
    pass->m_pipeline = context.pipelines.RequestNow(request);
    if (context.pipelines.GetStatus(pass->m_pipeline) != rendercore::PipelineStatus::Ready)
    {
        REALITY_LOG(LogRenderer, Error, "The pipeline of the ceilings of the shadow maps could not be created");
        return nullptr;
    }
    return pass;
}

void ShadowCeilingPass::AddPass(rendercore::RenderGraph& graph, rendercore::RdgTextureId maps,
                                rendercore::RdgTextureId ceilings, std::uint32_t slice, const TexelRect& rect,
                                std::uint32_t resolution)
{
    using rendercore::RdgAccess;
    using rendercore::RdgLoad;
    if (rect.IsEmpty())
    {
        return;
    }
    ShadowCeilingConstants constants;
    constants.firstTile = {rect.left / kTileTexels, rect.top / kTileTexels};
    constants.inverseResolution = 1.0f / static_cast<float>(resolution);
    const glm::uvec2 size =
        glm::uvec2(DivideUp(rect.right, kTileTexels), DivideUp(rect.bottom, kTileTexels)) - constants.firstTile;
    const bool isWhole = size == glm::uvec2(resolution / kTileTexels);

    const nvrhi::TextureSubresourceSet subresource(0, 1, slice, 1);
    graph.AddPass("ShadowCeiling", rendercore::RdgPassKind::Compute)
        .Read(maps, RdgAccess::NonPixelShaderRead, subresource)
        .Write(ceilings, RdgAccess::Uav, isWhole ? RdgLoad::Discard : RdgLoad::Keep, subresource)
        .Execute([this, maps, ceilings, constants, size, subresource](const rendercore::RdgPassContext& context) {
            nvrhi::BindingSetDesc desc;
            // Only the slice that is read: the others are in other states.
            desc.addItem(nvrhi::BindingSetItem::Texture_SRV(kMapsSlot, &context.GetTexture(maps), nvrhi::Format::UNKNOWN,
                                                            subresource, nvrhi::TextureDimension::Texture2DArray))
                .addItem(nvrhi::BindingSetItem::Sampler(kSamplerSlot, m_pointClamp))
                .addItem(nvrhi::BindingSetItem::Texture_UAV(kOutputSlot, &context.GetTexture(ceilings),
                                                            nvrhi::Format::UNKNOWN, subresource,
                                                            nvrhi::TextureDimension::Texture2DArray))
                .addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(constants)));
            nvrhi::IBindingSet* const set = m_context.bindingSets.Get(desc, *m_layout);
            nvrhi::IComputePipeline* const pipeline = m_context.pipelines.Get(m_pipeline);
            if (set == nullptr || pipeline == nullptr)
            {
                return;
            }
            nvrhi::ComputeState state;
            state.pipeline = pipeline;
            state.bindings.push_back(set);
            nvrhi::ICommandList& commands = context.GetCommandList();
            commands.setComputeState(state);
            commands.setPushConstants(&constants, sizeof(constants));
            commands.dispatch(size.x, size.y); // A group for each tile.
        });
}

} // namespace reality::renderer
