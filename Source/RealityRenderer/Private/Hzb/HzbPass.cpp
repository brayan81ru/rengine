#include "Hzb/HzbPass.h"

#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/HzbConstants.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Math/WorldOrigin.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderer/Scene/RelativeCamera.h>
#include <ShaderLayouts/HZB/BuildHzb.h>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <bit>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::HZB::BuildHzb::HzbConstants::Matches<HzbConstants>());

// The bindings of Shaders/HZB/BuildHzb.hlsl.
constexpr std::uint32_t kSourceSlot = 0;
constexpr std::uint32_t kFirstOutputSlot = 1;
constexpr std::uint32_t kPushConstantsSlot = kFirstOutputSlot + HzbPass::kMipsPerDispatch;

constexpr std::uint32_t kGroupSize = 8; // GROUP_SIZE of the shader.
static_assert(kGroupSize == 1u << (HzbPass::kMipsPerDispatch - 1));

nvrhi::TextureSubresourceSet GetMip(std::uint32_t mip) noexcept
{
    return {mip, 1, 0, 1};
}

constexpr std::uint32_t GetMipSize(std::uint32_t size, std::uint32_t mip) noexcept
{
    return std::max(size >> mip, 1u);
}

constexpr std::uint32_t GetGroupCount(std::uint32_t size) noexcept
{
    return (size + kGroupSize - 1) / kGroupSize;
}

} // namespace

HzbPass::HzbPass(const RendererContext& context) noexcept
    : m_context(context)
{
}

std::unique_ptr<HzbPass> HzbPass::Create(const RendererContext& context)
{
    std::unique_ptr<HzbPass> pass(new HzbPass(context));
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::Compute;
    desc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(kSourceSlot));
    for (std::uint32_t i = 0; i < kMipsPerDispatch; ++i)
    {
        desc.addItem(nvrhi::BindingLayoutItem::Texture_UAV(kFirstOutputSlot + i));
    }
    desc.addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(HzbConstants)));
    pass->m_layout = GpuFactory::CreateLayout(context.device, desc);
    if (!pass->m_layout)
    {
        return nullptr;
    }

    rendercore::ComputePipelineRequest request;
    request.shader = {"HZB/BuildHzb", "MainCS", nvrhi::ShaderType::Compute, {}};
    request.bindingLayouts.push_back(pass->m_layout);
    pass->m_pipeline = context.pipelines.RequestNow(request);
    if (context.pipelines.GetStatus(pass->m_pipeline) != rendercore::PipelineStatus::Ready)
    {
        REALITY_LOG(LogRenderer, Error, "The pipeline of the HZB could not be created");
        return nullptr;
    }
    return pass;
}

rhi::Extent2D HzbPass::GetExtent(rhi::Extent2D depthExtent) noexcept
{
    REALITY_ASSERT(!depthExtent.IsEmpty());
    const auto getSize = [](std::uint32_t size) { return std::bit_ceil(size / 2 + size % 2); };
    return {getSize(depthExtent.width), getSize(depthExtent.height)};
}

std::uint32_t HzbPass::GetMipCount(rhi::Extent2D depthExtent) noexcept
{
    const rhi::Extent2D extent = GetExtent(depthExtent);
    return static_cast<std::uint32_t>(std::bit_width(std::max(extent.width, extent.height)));
}

bool HzbPass::BeginFrame(rendercore::RenderGraph& graph, const RelativeCamera& camera, rhi::Extent2D extent)
{
    const bool hasHistory = m_hasHistory && m_texture && extent == m_depthExtent;
    m_hasHistory = false; // Until AddPasses.
    m_previous = {};
    m_id = rendercore::RdgTextureId::Invalid;

    const rhi::Extent2D size = GetExtent(extent);
    if (!m_texture || size != GetExtent(m_depthExtent))
    {
        if (extent == m_failedExtent)
        {
            return false;
        }
        nvrhi::TextureDesc desc;
        desc.width = size.width;
        desc.height = size.height;
        desc.mipLevels = GetMipCount(extent);
        desc.format = kFormat;
        desc.isUAV = true;
        desc.debugName = "HZB";
        desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
        m_texture = GpuFactory::CreateTexture(m_context.device, desc);
        m_failedExtent = m_texture ? rhi::Extent2D{} : extent;
        if (!m_texture)
        {
            return false;
        }
    }
    m_depthExtent = extent;
    m_id = graph.ImportTexture("HZB", *m_texture);
    m_currentOrigin = camera.origin;
    m_currentViewProjection = camera.viewProjection;
    if (hasHistory)
    {
        m_previous.texture = m_id;
        m_previous.depthExtent = extent;
        // From the space of this camera to that of the previous one, and then to its clip space.
        m_previous.viewProjection =
            glm::translate(m_viewProjection, core::WorldOrigin(m_origin).ToRelative(m_currentOrigin));
    }
    return true;
}

HzbView HzbPass::AddPasses(rendercore::RenderGraph& graph, rendercore::RdgTextureId depth)
{
    using rendercore::RdgAccess;
    REALITY_ASSERT_MSG(m_id != rendercore::RdgTextureId::Invalid, "BeginFrame comes first");
    const rhi::Extent2D extent = GetExtent(m_depthExtent);
    const std::uint32_t mipCount = GetMipCount(m_depthExtent);
    for (std::uint32_t firstMip = 0; firstMip < mipCount; firstMip += kMipsPerDispatch)
    {
        HzbConstants constants;
        constants.sourceExtent = firstMip == 0
            ? glm::uvec2(m_depthExtent.width, m_depthExtent.height)
            : glm::uvec2(GetMipSize(extent.width, firstMip - 1), GetMipSize(extent.height, firstMip - 1));
        constants.outputExtent = {GetMipSize(extent.width, firstMip), GetMipSize(extent.height, firstMip)};
        constants.outputCount = std::min(mipCount - firstMip, kMipsPerDispatch);

        rendercore::RdgPassBuilder pass = graph.AddPass("HZB", rendercore::RdgPassKind::Compute);
        if (firstMip == 0)
        {
            pass.Read(depth, RdgAccess::NonPixelShaderRead);
        }
        else
        {
            pass.Read(m_id, RdgAccess::NonPixelShaderRead, GetMip(firstMip - 1));
        }
        pass.Write(m_id, RdgAccess::Uav, rendercore::RdgLoad::Discard,
                   nvrhi::TextureSubresourceSet(firstMip, constants.outputCount, 0, 1));
        pass.Execute([this, depth, id = m_id, firstMip, constants](const rendercore::RdgPassContext& context) {
            nvrhi::ITexture& hzb = context.GetTexture(id);
            nvrhi::BindingSetDesc desc;
            desc.addItem(firstMip == 0 ? nvrhi::BindingSetItem::Texture_SRV(kSourceSlot, &context.GetTexture(depth))
                                       : nvrhi::BindingSetItem::Texture_SRV(kSourceSlot, &hzb, nvrhi::Format::UNKNOWN,
                                                                            GetMip(firstMip - 1)));
            for (std::uint32_t i = 0; i < kMipsPerDispatch; ++i)
            {
                // The shader writes none beyond the last one, but every descriptor must be valid.
                const std::uint32_t mip = firstMip + std::min(i, constants.outputCount - 1);
                desc.addItem(nvrhi::BindingSetItem::Texture_UAV(kFirstOutputSlot + i, &hzb, nvrhi::Format::UNKNOWN,
                                                                GetMip(mip)));
            }
            desc.addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(HzbConstants)));
            nvrhi::IBindingSet* const set = m_context.bindingSets.Get(desc, *m_layout);
            // Create left it ready, and PipelineLibrary never takes one back.
            nvrhi::IComputePipeline* const pipeline = m_context.pipelines.Get(m_pipeline);
            REALITY_ASSERT(pipeline != nullptr);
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
            commands.dispatch(GetGroupCount(constants.outputExtent.x), GetGroupCount(constants.outputExtent.y));
        });
    }

    m_origin = m_currentOrigin;
    m_viewProjection = m_currentViewProjection;
    m_hasHistory = true;
    return {m_id, m_currentViewProjection, m_depthExtent};
}

} // namespace reality::renderer
