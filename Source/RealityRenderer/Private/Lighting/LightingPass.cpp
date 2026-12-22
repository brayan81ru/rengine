#include "Lighting/LightingPass.h"

#include "Deferred/GBuffer.h"
#include "Lighting/LightingInputs.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/ViewConstants.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <ShaderLayouts/Lighting/DeferredLighting.h>

#include <nvrhi/utils.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::Lighting::DeferredLighting::ViewConstants::Matches<ViewConstants>());
static_assert(shaderlayout::Lighting::DeferredLighting::LightingConstants::Matches<LightingConstants>());
static_assert(shaderlayout::Lighting::DeferredLighting::EnvironmentConstants::Matches<EnvironmentConstants>());

// The bindings of Shaders/Lighting/DeferredLighting.hlsl. The textures of the G-buffer go from kFirstTextureSlot.
constexpr std::uint32_t kViewSlot = 0;
constexpr std::uint32_t kLightingSlot = 1;
constexpr std::uint32_t kFirstTextureSlot = 2;
constexpr std::uint32_t kTextureCount = 4;
constexpr std::uint32_t kSamplerSlot = kFirstTextureSlot + kTextureCount;
constexpr std::uint32_t kEnvironmentSlot = kSamplerSlot + 1;
constexpr std::uint32_t kSpecularSlot = kEnvironmentSlot + 1;
constexpr std::uint32_t kIrradianceSlot = kSpecularSlot + 1;

std::array<rendercore::RdgTextureId, kTextureCount> GetTextures(const GBuffer& gbuffer,
                                                                rendercore::RdgTextureId dfg) noexcept
{
    return {gbuffer.baseColor, gbuffer.normal, gbuffer.surface, dfg};
}

DirectionalLightData MakeLight(const DirectionalLightProxy& light, float exposure) noexcept
{
    DirectionalLightData data;
    data.toLight = -light.direction;
    data.cosAngularRadius = std::cos(light.angularRadius);
    data.illuminance = light.color * (light.illuminance * exposure);
    data.sinAngularRadius = std::sin(light.angularRadius);
    return data;
}

} // namespace

LightingPass::LightingPass(const RendererContext& context, nvrhi::IBuffer& view) noexcept
    : m_context(context)
    , m_viewBuffer(&view)
{
}

std::unique_ptr<LightingPass> LightingPass::Create(const RendererContext& context, nvrhi::IBuffer& view)
{
    std::unique_ptr<LightingPass> pass(new LightingPass(context, view));
    pass->m_lightingBuffer = GpuFactory::CreateBuffer(
        context.device,
        nvrhi::utils::CreateVolatileConstantBufferDesc(static_cast<std::uint32_t>(sizeof(LightingConstants)),
                                                       "Lighting", rhi::FramesInFlight::kMaxCount + 1));
    pass->m_environmentBuffer = GpuFactory::CreateBuffer(
        context.device,
        nvrhi::utils::CreateVolatileConstantBufferDesc(static_cast<std::uint32_t>(sizeof(EnvironmentConstants)),
                                                       "Environment", rhi::FramesInFlight::kMaxCount + 1));

    nvrhi::SamplerDesc sampler;
    sampler.setAllFilters(true);
    sampler.setAllAddressModes(nvrhi::SamplerAddressMode::Clamp);
    pass->m_linearClamp = context.samplers.Get(sampler);

    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::Pixel;
    desc.addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(kViewSlot))
        .addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(kLightingSlot));
    for (std::uint32_t i = 0; i < kTextureCount; ++i)
    {
        desc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(kFirstTextureSlot + i));
    }
    desc.addItem(nvrhi::BindingLayoutItem::Sampler(kSamplerSlot))
        .addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(kEnvironmentSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kSpecularSlot))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(kIrradianceSlot));
    pass->m_layout = GpuFactory::CreateLayout(context.device, desc);
    if (!pass->m_lightingBuffer || !pass->m_environmentBuffer || !pass->m_linearClamp || !pass->m_layout)
    {
        REALITY_LOG(LogRenderer, Error, "The resources of the lighting could not be created");
        return nullptr;
    }

    rendercore::GraphicsPipelineRequest request;
    request.vertexShader = {"Lighting/DeferredLighting", "mainVS", nvrhi::ShaderType::Vertex, {}};
    request.pixelShader = rendercore::ShaderKey{"Lighting/DeferredLighting", "mainPS", nvrhi::ShaderType::Pixel, {}};
    request.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    // The triangle is at depth 0, infinity: it is only nearer than nothing, so Less keeps the pixels with geometry.
    request.renderState.depthStencilState.depthTestEnable = true;
    request.renderState.depthStencilState.depthWriteEnable = false;
    request.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::Less;
    request.renderState.blendState.targets[0]
        .setBlendEnable(true)
        .setSrcBlend(nvrhi::BlendFactor::One)
        .setDestBlend(nvrhi::BlendFactor::One)
        .setSrcBlendAlpha(nvrhi::BlendFactor::Zero)
        .setDestBlendAlpha(nvrhi::BlendFactor::One);
    request.bindingLayouts.push_back(pass->m_layout);
    request.framebufferInfo.addColorFormat(GBuffer::kSceneColorFormat).setDepthFormat(GBuffer::kDepthFormat);
    pass->m_pipeline = context.pipelines.RequestNow(request);
    if (context.pipelines.GetStatus(pass->m_pipeline) != rendercore::PipelineStatus::Ready)
    {
        REALITY_LOG(LogRenderer, Error, "The pipeline of the lighting could not be created");
        return nullptr;
    }
    return pass;
}

LightingConstants LightingPass::MakeConstants(std::span<const DirectionalLightProxy> lights, float exposure)
{
    // Sorted by insertion: there are very few.
    std::array<const DirectionalLightProxy*, LightingConstants::kMaxDirectionalLights> brightest{};
    std::size_t count = 0;
    std::size_t total = 0;
    for (const DirectionalLightProxy& light : lights)
    {
        if (!(light.illuminance > 0.0f))
        {
            continue;
        }
        ++total;
        std::size_t position = count;
        while (position > 0 && brightest[position - 1]->illuminance < light.illuminance)
        {
            --position;
        }
        if (position == brightest.size())
        {
            continue;
        }
        count = std::min(count + 1, brightest.size());
        for (std::size_t i = count - 1; i > position; --i)
        {
            brightest[i] = brightest[i - 1];
        }
        brightest[position] = &light;
    }

    static std::atomic<bool> isLogged = false;
    if (total > brightest.size() && !isLogged.exchange(true))
    {
        REALITY_LOG(LogRenderer, Warning, "The scene has {} directional lights: only the {} brightest are used", total,
                    brightest.size());
    }

    LightingConstants constants;
    for (std::size_t i = 0; i < count; ++i)
    {
        constants.directionalLights[i] = MakeLight(*brightest[i], exposure);
    }
    constants.directionalLightCount = static_cast<std::uint32_t>(count);
    return constants;
}

void LightingPass::AddPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const LightingInputs& inputs)
{
    REALITY_ASSERT(inputs.dfg != rendercore::RdgTextureId::Invalid);
    REALITY_ASSERT(inputs.environmentTextures.specular != rendercore::RdgTextureId::Invalid);
    REALITY_ASSERT(inputs.environmentTextures.irradiance != rendercore::RdgBufferId::Invalid);
    m_lighting = MakeConstants(inputs.directionalLights, inputs.exposure);
    m_environment = inputs.environment;

    const auto textures = GetTextures(gbuffer, inputs.dfg);
    const EnvironmentTextures maps = inputs.environmentTextures;
    rendercore::RdgPassBuilder pass = graph.AddPass("Lighting", rendercore::RdgPassKind::Raster);
    for (const rendercore::RdgTextureId texture : textures)
    {
        pass.Read(texture, rendercore::RdgAccess::PixelShaderRead);
    }
    pass.Read(maps.specular, rendercore::RdgAccess::PixelShaderRead);
    pass.Read(maps.irradiance, rendercore::RdgAccess::PixelShaderRead);
    pass.Color({.texture = gbuffer.sceneColor, .load = rendercore::RdgLoad::Keep});
    pass.Depth({.texture = gbuffer.depth, .load = rendercore::RdgLoad::Keep, .isReadOnly = true});
    pass.Execute([this, textures, maps](const rendercore::RdgPassContext& context) {
        nvrhi::BindingSetDesc desc;
        desc.addItem(nvrhi::BindingSetItem::ConstantBuffer(kViewSlot, m_viewBuffer))
            .addItem(nvrhi::BindingSetItem::ConstantBuffer(kLightingSlot, m_lightingBuffer));
        std::uint32_t slot = kFirstTextureSlot;
        for (const rendercore::RdgTextureId texture : textures)
        {
            desc.addItem(nvrhi::BindingSetItem::Texture_SRV(slot++, &context.GetTexture(texture)));
        }
        desc.addItem(nvrhi::BindingSetItem::Sampler(kSamplerSlot, m_linearClamp))
            .addItem(nvrhi::BindingSetItem::ConstantBuffer(kEnvironmentSlot, m_environmentBuffer))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kSpecularSlot, &context.GetTexture(maps.specular)))
            .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(kIrradianceSlot, &context.GetBuffer(maps.irradiance)));
        nvrhi::IBindingSet* const set = m_context.bindingSets.Get(desc, *m_layout);
        nvrhi::IGraphicsPipeline* const pipeline = m_context.pipelines.Get(m_pipeline);
        if (set == nullptr || pipeline == nullptr)
        {
            return;
        }

        nvrhi::ICommandList& commands = context.GetCommandList();
        commands.writeBuffer(m_lightingBuffer, &m_lighting, sizeof(m_lighting));
        commands.writeBuffer(m_environmentBuffer, &m_environment, sizeof(m_environment));
        nvrhi::IFramebuffer& framebuffer = context.GetFramebuffer();
        nvrhi::GraphicsState state;
        state.pipeline = pipeline;
        state.framebuffer = &framebuffer;
        state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
        state.bindings.push_back(set);
        commands.setGraphicsState(state);
        commands.draw(nvrhi::DrawArguments().setVertexCount(3));
    });
}

} // namespace reality::renderer
