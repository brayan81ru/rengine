#include "Environment/EnvironmentPrefilter.h"

#include "Environment/EnvironmentMaps.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/PrefilterConstants.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <ShaderLayouts/Environment/Prefilter.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <initializer_list>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::Environment::Prefilter::PrefilterConstants::Matches<PrefilterConstants>());

// The bindings of Shaders/Environment/Prefilter.hlsl.
constexpr std::uint32_t kOutputSlot = 0;
constexpr std::uint32_t kSourceSlot = 1;
constexpr std::uint32_t kSamplerSlot = 2;
constexpr std::uint32_t kIrradianceSlot = 3;
constexpr std::uint32_t kPushConstantsSlot = 4;

constexpr std::uint32_t kGroupSize = 8;
constexpr std::uint32_t kFaceCount = 6;
constexpr std::uint32_t kIrradianceSourceSize = 64; // At most: harmonics of 3 bands do not see more detail.

nvrhi::TextureSubresourceSet GetMip(std::uint32_t mip) noexcept
{
    return {mip, 1, 0, nvrhi::TextureSubresourceSet::AllArraySlices};
}

// Storage images of cubes are arrays in every shading language.
nvrhi::BindingSetItem MakeOutput(nvrhi::ITexture& cube, std::uint32_t mip)
{
    return nvrhi::BindingSetItem::Texture_UAV(kOutputSlot, &cube, nvrhi::Format::UNKNOWN, GetMip(mip),
                                              nvrhi::TextureDimension::Texture2DArray);
}

void Dispatch(const RendererContext& renderer, const rendercore::RdgPassContext& context,
              rendercore::ComputePipelineId pipelineId, nvrhi::BindingSetDesc& desc, nvrhi::IBindingLayout& layout,
              const PrefilterConstants& constants, std::uint32_t groups, std::uint32_t layers)
{
    desc.addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(constants)));
    nvrhi::IBindingSet* const set = renderer.bindingSets.Get(desc, layout);
    // Create left it ready, and PipelineLibrary never takes one back.
    nvrhi::IComputePipeline* const pipeline = renderer.pipelines.Get(pipelineId);
    REALITY_ASSERT(pipeline != nullptr);
    if (set == nullptr || pipeline == nullptr)
    {
        return;
    }
    nvrhi::ComputeState state;
    state.pipeline = pipeline;
    renderer.tables.AddSets(state.bindings);
    state.bindings.push_back(set);
    nvrhi::ICommandList& commands = context.GetCommandList();
    commands.setComputeState(state);
    commands.setPushConstants(&constants, sizeof(constants));
    commands.dispatch(groups, groups, layers);
}

constexpr std::uint32_t GetGroupCount(std::uint32_t size) noexcept
{
    return (size + kGroupSize - 1) / kGroupSize;
}

} // namespace

EnvironmentPrefilter::EnvironmentPrefilter(const RendererContext& context) noexcept
    : m_context(context)
{
}

std::unique_ptr<EnvironmentPrefilter> EnvironmentPrefilter::Create(const RendererContext& context)
{
    std::unique_ptr<EnvironmentPrefilter> prefilter(new EnvironmentPrefilter(context));

    nvrhi::SamplerDesc sampler;
    sampler.setAllFilters(true);
    sampler.setAllAddressModes(nvrhi::SamplerAddressMode::Clamp);
    prefilter->m_cubeSampler = context.samplers.Get(sampler);
    sampler.setAddressU(nvrhi::SamplerAddressMode::Wrap);
    prefilter->m_equirectSampler = context.samplers.Get(sampler);

    const auto createLayout = [&](std::initializer_list<nvrhi::BindingLayoutItem> items) {
        nvrhi::BindingLayoutDesc desc;
        desc.visibility = nvrhi::ShaderType::Compute;
        for (const nvrhi::BindingLayoutItem& item : items)
        {
            desc.addItem(item);
        }
        desc.addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(PrefilterConstants)));
        return GpuFactory::CreateLayout(context.device, desc);
    };
    prefilter->m_projectLayout = createLayout({nvrhi::BindingLayoutItem::Texture_UAV(kOutputSlot),
                                               nvrhi::BindingLayoutItem::Sampler(kSamplerSlot)});
    prefilter->m_cubeLayout = createLayout({nvrhi::BindingLayoutItem::Texture_UAV(kOutputSlot),
                                            nvrhi::BindingLayoutItem::Texture_SRV(kSourceSlot),
                                            nvrhi::BindingLayoutItem::Sampler(kSamplerSlot)});
    prefilter->m_irradianceLayout = createLayout({nvrhi::BindingLayoutItem::Texture_SRV(kSourceSlot),
                                                  nvrhi::BindingLayoutItem::StructuredBuffer_UAV(kIrradianceSlot)});
    if (!prefilter->m_cubeSampler || !prefilter->m_equirectSampler || !prefilter->m_projectLayout
        || !prefilter->m_cubeLayout || !prefilter->m_irradianceLayout)
    {
        REALITY_LOG(LogRenderer, Error, "The resources of the environment filter could not be created");
        return nullptr;
    }

    const auto createPipeline = [&](const char* entry, const nvrhi::BindingLayoutHandle& layout,
                                    rendercore::ComputePipelineId& id) {
        rendercore::ComputePipelineRequest request;
        request.shader = {"Environment/Prefilter", entry, nvrhi::ShaderType::Compute, {}};
        context.tables.AddLayouts(request.bindingLayouts);
        request.bindingLayouts.push_back(layout);
        id = context.pipelines.RequestNow(request);
        return context.pipelines.GetStatus(id) == rendercore::PipelineStatus::Ready;
    };
    if (!createPipeline("ProjectCS", prefilter->m_projectLayout, prefilter->m_project)
        || !createPipeline("DownsampleCS", prefilter->m_cubeLayout, prefilter->m_downsample)
        || !createPipeline("SpecularCS", prefilter->m_cubeLayout, prefilter->m_specular)
        || !createPipeline("IrradianceCS", prefilter->m_irradianceLayout, prefilter->m_irradiance))
    {
        REALITY_LOG(LogRenderer, Error, "The pipelines of the environment filter could not be created");
        return nullptr;
    }
    return prefilter;
}

void EnvironmentPrefilter::AddPasses(rendercore::RenderGraph& graph, rhi::BindlessTextureIndex source,
                                     std::uint32_t sourceWidth, const EnvironmentTextures& output, std::uint32_t size,
                                     std::uint32_t mipCount, std::uint32_t sampleCount)
{
    using rendercore::RdgAccess;
    using rendercore::RdgLoad;
    using rendercore::RdgPassContext;
    using rendercore::RdgPassKind;
    REALITY_ASSERT(source != rhi::BindlessTextureIndex::Invalid);
    REALITY_ASSERT(std::has_single_bit(size) && mipCount > 0 && (size >> (mipCount - 1)) > 0);

    rendercore::RdgTextureDesc cubeDesc;
    cubeDesc.width = size;
    cubeDesc.height = size;
    cubeDesc.arraySize = kFaceCount;
    cubeDesc.mipLevels = static_cast<std::uint32_t>(std::bit_width(size));
    cubeDesc.format = EnvironmentMaps::kSpecularFormat;
    cubeDesc.dimension = nvrhi::TextureDimension::TextureCube;
    const rendercore::RdgTextureId cube = graph.CreateTexture("Environment.Source", cubeDesc);

    {
        PrefilterConstants constants;
        constants.outputSize = size;
        constants.sourceTexture = static_cast<std::uint32_t>(source);
        // A face has a quarter of a turn, and the texture, the whole of it.
        constants.sourceLod =
            std::max(std::log2(static_cast<float>(sourceWidth) / (4.0f * static_cast<float>(size))), 0.0f);
        rendercore::RdgPassBuilder pass = graph.AddPass("Environment.Project", RdgPassKind::Compute);
        pass.Write(cube, RdgAccess::Uav, RdgLoad::Discard, GetMip(0));
        pass.Execute([this, cube, constants](const RdgPassContext& context) {
            nvrhi::BindingSetDesc desc;
            desc.addItem(MakeOutput(context.GetTexture(cube), 0))
                .addItem(nvrhi::BindingSetItem::Sampler(kSamplerSlot, m_equirectSampler));
            Dispatch(m_context, context, m_project, desc, *m_projectLayout, constants,
                     GetGroupCount(constants.outputSize), kFaceCount);
        });
    }

    for (std::uint32_t mip = 1; mip < cubeDesc.mipLevels; ++mip)
    {
        PrefilterConstants constants;
        constants.outputSize = size >> mip;
        rendercore::RdgPassBuilder pass = graph.AddPass("Environment.Downsample", RdgPassKind::Compute);
        pass.Read(cube, RdgAccess::NonPixelShaderRead, GetMip(mip - 1));
        pass.Write(cube, RdgAccess::Uav, RdgLoad::Discard, GetMip(mip));
        pass.Execute([this, cube, mip, constants](const RdgPassContext& context) {
            nvrhi::ITexture& texture = context.GetTexture(cube);
            nvrhi::BindingSetDesc desc;
            desc.addItem(MakeOutput(texture, mip))
                .addItem(nvrhi::BindingSetItem::Texture_SRV(kSourceSlot, &texture, nvrhi::Format::UNKNOWN,
                                                            GetMip(mip - 1), nvrhi::TextureDimension::Texture2DArray))
                .addItem(nvrhi::BindingSetItem::Sampler(kSamplerSlot, m_cubeSampler));
            Dispatch(m_context, context, m_downsample, desc, *m_cubeLayout, constants,
                     GetGroupCount(constants.outputSize), kFaceCount);
        });
    }

    for (std::uint32_t mip = 0; mip < mipCount; ++mip)
    {
        PrefilterConstants constants;
        constants.outputSize = size >> mip;
        constants.sampleCount = sampleCount;
        constants.roughness = GetPerceptualRoughness(mip, mipCount);
        constants.sourceSize = size;
        const rendercore::RdgTextureId specular = output.specular;
        rendercore::RdgPassBuilder pass = graph.AddPass("Environment.Specular", RdgPassKind::Compute);
        pass.Read(cube, RdgAccess::NonPixelShaderRead);
        pass.Write(specular, RdgAccess::Uav, RdgLoad::Discard, GetMip(mip));
        pass.Execute([this, cube, specular, mip, constants](const RdgPassContext& context) {
            nvrhi::BindingSetDesc desc;
            desc.addItem(MakeOutput(context.GetTexture(specular), mip))
                .addItem(nvrhi::BindingSetItem::Texture_SRV(kSourceSlot, &context.GetTexture(cube)))
                .addItem(nvrhi::BindingSetItem::Sampler(kSamplerSlot, m_cubeSampler));
            Dispatch(m_context, context, m_specular, desc, *m_cubeLayout, constants,
                     GetGroupCount(constants.outputSize), kFaceCount);
        });
    }

    {
        PrefilterConstants constants;
        constants.sourceSize = size;
        constants.sourceLod = static_cast<float>(std::bit_width(size / std::min(size, kIrradianceSourceSize)) - 1);
        const rendercore::RdgBufferId irradiance = output.irradiance;
        rendercore::RdgPassBuilder pass = graph.AddPass("Environment.Irradiance", RdgPassKind::Compute);
        pass.Read(cube, RdgAccess::NonPixelShaderRead);
        pass.Write(irradiance, RdgAccess::Uav, RdgLoad::Discard);
        pass.Execute([this, cube, irradiance, constants](const RdgPassContext& context) {
            nvrhi::BindingSetDesc desc;
            desc.addItem(nvrhi::BindingSetItem::Texture_SRV(kSourceSlot, &context.GetTexture(cube),
                                                            nvrhi::Format::UNKNOWN, nvrhi::AllSubresources,
                                                            nvrhi::TextureDimension::Texture2DArray))
                .addItem(nvrhi::BindingSetItem::StructuredBuffer_UAV(kIrradianceSlot, &context.GetBuffer(irradiance)));
            Dispatch(m_context, context, m_irradiance, desc, *m_irradianceLayout, constants, 1, 1);
        });
    }
}

float EnvironmentPrefilter::GetPerceptualRoughness(std::uint32_t mip, std::uint32_t mipCount) noexcept
{
    REALITY_ASSERT(mip < mipCount);
    return mipCount > 1 ? 1.0f - std::sqrt(1.0f - static_cast<float>(mip) / static_cast<float>(mipCount - 1)) : 0.0f;
}

} // namespace reality::renderer
