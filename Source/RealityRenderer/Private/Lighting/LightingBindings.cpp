#include "Lighting/LightingBindings.h"

#include "Lighting/LightingInputs.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/LightingConstants.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRenderCore/RDG/RdgPassBuilder.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>

#include <nvrhi/utils.h>

#include <cstddef>

namespace reality::renderer
{
namespace
{

constexpr std::uint32_t kLightingSlot = 0;
constexpr std::uint32_t kEnvironmentSlot = 1;
constexpr std::uint32_t kLightGridSlot = 2;
constexpr std::uint32_t kDfgSlot = 3;
constexpr std::uint32_t kSpecularSlot = 4;
constexpr std::uint32_t kIrradianceSlot = 5;
constexpr std::uint32_t kLightsSlot = 6;
constexpr std::uint32_t kCellsSlot = 7;
constexpr std::uint32_t kSamplerSlot = 8;
constexpr std::uint32_t kShadowConstantsSlot = 9;
constexpr std::uint32_t kShadowAtlasSlot = 10;
constexpr std::uint32_t kShadowAtlasCeilingsSlot = 11;
constexpr std::uint32_t kLocalShadowsSlot = 12;
constexpr std::uint32_t kLocalShadowFacesSlot = 13;
constexpr std::uint32_t kPointSamplerSlot = 14;
static_assert(kPointSamplerSlot + 1 == LightingBindings::kSlotCount);

nvrhi::BufferHandle CreateConstantBuffer(const RendererContext& context, std::size_t size, const char* name)
{
    return GpuFactory::CreateBuffer(
        context.device, nvrhi::utils::CreateVolatileConstantBufferDesc(static_cast<std::uint32_t>(size), name,
                                                                       rhi::FramesInFlight::kMaxCount + 1));
}

} // namespace

LightingBindings::Resources LightingBindings::CreateResources(const RendererContext& context)
{
    Resources resources;
    resources.lighting = CreateConstantBuffer(context, sizeof(LightingConstants), "Lighting");
    resources.environment = CreateConstantBuffer(context, sizeof(EnvironmentConstants), "Environment");
    nvrhi::SamplerDesc sampler;
    sampler.setAllFilters(true);
    sampler.setAllAddressModes(nvrhi::SamplerAddressMode::Clamp);
    resources.linearClamp = context.samplers.Get(sampler);
    sampler.setAllFilters(false);
    resources.pointClamp = context.samplers.Get(sampler);
    if (!resources.IsValid())
    {
        REALITY_LOG(LogRenderer, Error, "The resources of the lighting could not be created");
    }
    return resources;
}

void LightingBindings::AddLayoutItems(nvrhi::BindingLayoutDesc& desc, std::uint32_t firstSlot)
{
    using Item = nvrhi::BindingLayoutItem;
    desc.addItem(Item::VolatileConstantBuffer(firstSlot + kLightingSlot))
        .addItem(Item::VolatileConstantBuffer(firstSlot + kEnvironmentSlot))
        .addItem(Item::VolatileConstantBuffer(firstSlot + kLightGridSlot))
        .addItem(Item::Texture_SRV(firstSlot + kDfgSlot))
        .addItem(Item::Texture_SRV(firstSlot + kSpecularSlot))
        .addItem(Item::StructuredBuffer_SRV(firstSlot + kIrradianceSlot))
        .addItem(Item::StructuredBuffer_SRV(firstSlot + kLightsSlot))
        .addItem(Item::StructuredBuffer_SRV(firstSlot + kCellsSlot))
        .addItem(Item::Sampler(firstSlot + kSamplerSlot))
        .addItem(Item::VolatileConstantBuffer(firstSlot + kShadowConstantsSlot))
        .addItem(Item::Texture_SRV(firstSlot + kShadowAtlasSlot))
        .addItem(Item::Texture_SRV(firstSlot + kShadowAtlasCeilingsSlot))
        .addItem(Item::StructuredBuffer_SRV(firstSlot + kLocalShadowsSlot))
        .addItem(Item::StructuredBuffer_SRV(firstSlot + kLocalShadowFacesSlot))
        .addItem(Item::Sampler(firstSlot + kPointSamplerSlot));
}

LightingBindings::Inputs LightingBindings::DeclareReads(rendercore::RdgPassBuilder& pass, const LightingInputs& inputs)
{
    using rendercore::RdgAccess;
    REALITY_ASSERT(inputs.dfg != rendercore::RdgTextureId::Invalid);
    REALITY_ASSERT(inputs.environmentTextures.specular != rendercore::RdgTextureId::Invalid);
    REALITY_ASSERT(inputs.environmentTextures.irradiance != rendercore::RdgBufferId::Invalid);
    REALITY_ASSERT(inputs.lightGrid.IsValid());
    REALITY_ASSERT(inputs.shadows.constants != nullptr && inputs.localShadows.IsValid());
    pass.Read(inputs.dfg, RdgAccess::PixelShaderRead)
        .Read(inputs.environmentTextures.specular, RdgAccess::PixelShaderRead)
        .Read(inputs.environmentTextures.irradiance, RdgAccess::PixelShaderRead)
        .Read(inputs.lightGrid.lights, RdgAccess::PixelShaderRead)
        .Read(inputs.lightGrid.cells, RdgAccess::PixelShaderRead)
        .Read(inputs.localShadows.atlas, RdgAccess::PixelShaderRead)
        .Read(inputs.localShadows.ceilings, RdgAccess::PixelShaderRead)
        .Read(inputs.localShadows.lights, RdgAccess::PixelShaderRead)
        .Read(inputs.localShadows.faces, RdgAccess::PixelShaderRead);
    return {inputs.dfg, inputs.environmentTextures, inputs.lightGrid, inputs.shadows.constants, inputs.localShadows};
}

void LightingBindings::AddSetItems(nvrhi::BindingSetDesc& desc, std::uint32_t firstSlot,
                                   const rendercore::RdgPassContext& context, const Resources& resources,
                                   const Inputs& inputs)
{
    using Item = nvrhi::BindingSetItem;
    desc.addItem(Item::ConstantBuffer(firstSlot + kLightingSlot, resources.lighting))
        .addItem(Item::ConstantBuffer(firstSlot + kEnvironmentSlot, resources.environment))
        .addItem(Item::ConstantBuffer(firstSlot + kLightGridSlot, inputs.lightGrid.constants))
        .addItem(Item::Texture_SRV(firstSlot + kDfgSlot, &context.GetTexture(inputs.dfg)))
        .addItem(Item::Texture_SRV(firstSlot + kSpecularSlot, &context.GetTexture(inputs.environment.specular)))
        .addItem(Item::StructuredBuffer_SRV(firstSlot + kIrradianceSlot,
                                            &context.GetBuffer(inputs.environment.irradiance)))
        .addItem(Item::StructuredBuffer_SRV(firstSlot + kLightsSlot, &context.GetBuffer(inputs.lightGrid.lights)))
        .addItem(Item::StructuredBuffer_SRV(firstSlot + kCellsSlot, &context.GetBuffer(inputs.lightGrid.cells)))
        .addItem(Item::Sampler(firstSlot + kSamplerSlot, resources.linearClamp))
        .addItem(Item::ConstantBuffer(firstSlot + kShadowConstantsSlot, inputs.shadowConstants))
        .addItem(Item::Texture_SRV(firstSlot + kShadowAtlasSlot, &context.GetTexture(inputs.localShadows.atlas)))
        .addItem(Item::Texture_SRV(firstSlot + kShadowAtlasCeilingsSlot,
                                   &context.GetTexture(inputs.localShadows.ceilings)))
        .addItem(Item::StructuredBuffer_SRV(firstSlot + kLocalShadowsSlot,
                                            &context.GetBuffer(inputs.localShadows.lights)))
        .addItem(Item::StructuredBuffer_SRV(firstSlot + kLocalShadowFacesSlot,
                                            &context.GetBuffer(inputs.localShadows.faces)))
        .addItem(Item::Sampler(firstSlot + kPointSamplerSlot, resources.pointClamp));
}

} // namespace reality::renderer
