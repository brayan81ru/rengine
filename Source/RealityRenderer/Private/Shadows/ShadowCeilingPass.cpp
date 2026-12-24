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

#include <utility>
#include <vector>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::Shadows::ShadowCeiling::ShadowCeilingConstants::Matches<ShadowCeilingConstants>());
static_assert(CascadeSettings::kMinResolution % ShadowCeilingPass::kLastTileTexels == 0);

// The bindings of Shaders/Shadows/ShadowCeiling.hlsl.
constexpr std::uint32_t kMapsSlot = 0;
constexpr std::uint32_t kSamplerSlot = 1;
constexpr std::uint32_t kOutputSlot = 2;
constexpr std::uint32_t kPushConstantsSlot = kOutputSlot + ShadowCeilingPass::kLevels;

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
        .addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(ShadowCeilingConstants)));
    for (std::uint32_t level = 0; level < kLevels; ++level)
    {
        desc.addItem(nvrhi::BindingLayoutItem::Texture_UAV(kOutputSlot + level));
    }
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

void ShadowCeilingPass::AddPass(rendercore::RenderGraph& graph, rendercore::RdgTextureId maps, std::uint32_t mapSlice,
                                rendercore::RdgTextureId ceilings, std::uint32_t ceilingSlice,
                                std::span<const TexelRect> rects, std::uint32_t resolution)
{
    using rendercore::RdgAccess;
    using rendercore::RdgLoad;
    struct Dispatch
    {
        ShadowCeilingConstants constants;
        glm::uvec2 size{0};
    };
    std::vector<Dispatch> dispatches;
    bool isWhole = false;
    for (const TexelRect& rect : rects)
    {
        if (rect.IsEmpty())
        {
            continue;
        }
        Dispatch& dispatch = dispatches.emplace_back();
        dispatch.constants.firstTile = {rect.left / kLastTileTexels, rect.top / kLastTileTexels};
        dispatch.constants.inverseResolution = 1.0f / static_cast<float>(resolution);
        dispatch.size = glm::uvec2(DivideUp(rect.right, kLastTileTexels), DivideUp(rect.bottom, kLastTileTexels))
            - dispatch.constants.firstTile;
        isWhole = isWhole || dispatch.size == glm::uvec2(resolution / kLastTileTexels);
    }
    if (dispatches.empty())
    {
        return;
    }

    const nvrhi::TextureSubresourceSet mapSubresource(0, 1, mapSlice, 1);
    const nvrhi::TextureSubresourceSet ceilingSubresource(0, kLevels, ceilingSlice, 1);
    graph.AddPass("ShadowCeiling", rendercore::RdgPassKind::Compute)
        .Read(maps, RdgAccess::NonPixelShaderRead, mapSubresource)
        .Write(ceilings, RdgAccess::Uav, isWhole ? RdgLoad::Discard : RdgLoad::Keep, ceilingSubresource)
        .Execute([this, maps, ceilings, groups = std::move(dispatches), mapSubresource,
                  ceilingSlice](const rendercore::RdgPassContext& context) {
            nvrhi::BindingSetDesc desc;
            // Only the slice that is read: the others are in other states.
            desc.addItem(nvrhi::BindingSetItem::Texture_SRV(kMapsSlot, &context.GetTexture(maps), nvrhi::Format::UNKNOWN,
                                                            mapSubresource, nvrhi::TextureDimension::Texture2DArray))
                .addItem(nvrhi::BindingSetItem::Sampler(kSamplerSlot, m_pointClamp))
                .addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(ShadowCeilingConstants)));
            for (std::uint32_t level = 0; level < kLevels; ++level)
            {
                desc.addItem(nvrhi::BindingSetItem::Texture_UAV(
                    kOutputSlot + level, &context.GetTexture(ceilings), nvrhi::Format::UNKNOWN,
                    nvrhi::TextureSubresourceSet(level, 1, ceilingSlice, 1), nvrhi::TextureDimension::Texture2DArray));
            }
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
            for (const Dispatch& dispatch : groups)
            {
                commands.setPushConstants(&dispatch.constants, sizeof(dispatch.constants));
                commands.dispatch(dispatch.size.x, dispatch.size.y); // A group for each tile.
            }
        });
}

} // namespace reality::renderer
