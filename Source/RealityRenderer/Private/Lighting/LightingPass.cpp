#include "Lighting/LightingPass.h"

#include "Deferred/GBuffer.h"
#include "Lighting/LightingInputs.h"
#include "Material/MaterialPrograms.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/LightGridConstants.h"
#include "ShaderTypes/LightingPassConstants.h"
#include "ShaderTypes/PunctualLightData.h"
#include "ShaderTypes/ViewConstants.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Material/ShaderBaseDesc.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <ShaderLayouts/Lighting/DeferredLighting.h>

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
static_assert(shaderlayout::Lighting::DeferredLighting::LightGridConstants::Matches<LightGridConstants>());
static_assert(shaderlayout::Lighting::DeferredLighting::PunctualLightData::Matches<PunctualLightData>());
static_assert(shaderlayout::Lighting::DeferredLighting::LightingPassConstants::Matches<LightingPassConstants>());

// The bindings of Shaders/Lighting/DeferredLighting.hlsli. The textures of the G-buffer go from kFirstTextureSlot.
constexpr std::uint32_t kViewSlot = 0;
constexpr std::uint32_t kFirstTextureSlot = 1;
constexpr std::uint32_t kTextureCount = 4;
constexpr std::uint32_t kLightingSlot = kFirstTextureSlot + kTextureCount;
constexpr std::uint32_t kSunVisibilitySlot = kLightingSlot + LightingBindings::kSlotCount;
constexpr std::uint32_t kPushConstantsSlot = kSunVisibilitySlot + 1;

std::array<rendercore::RdgTextureId, kTextureCount> GetTextures(const GBuffer& gbuffer) noexcept
{
    return {gbuffer.baseColor, gbuffer.normal, gbuffer.surface, gbuffer.depth};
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

std::unique_ptr<LightingPass> LightingPass::Create(const RendererContext& context, nvrhi::IBuffer& view,
                                                   const MaterialPrograms& programs)
{
    std::unique_ptr<LightingPass> pass(new LightingPass(context, view));
    pass->m_resources = LightingBindings::CreateResources(context);
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::Pixel;
    desc.addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(kViewSlot));
    for (std::uint32_t i = 0; i < kTextureCount; ++i)
    {
        desc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(kFirstTextureSlot + i));
    }
    LightingBindings::AddLayoutItems(desc, kLightingSlot);
    desc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(kSunVisibilitySlot));
    desc.addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(LightingPassConstants)));
    pass->m_layout = GpuFactory::CreateLayout(context.device, desc);
    if (!pass->m_resources.IsValid() || !pass->m_layout)
    {
        return nullptr;
    }

    rendercore::GraphicsPipelineRequest request;
    request.vertexShader = {"Lighting/DeferredLighting", "mainVS", nvrhi::ShaderType::Vertex, {}};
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
    for (const core::ShaderBaseDesc* const base : programs.GetShadingModels())
    {
        request.pixelShader = rendercore::ShaderKey{base->m_lightingShader, "mainPS", nvrhi::ShaderType::Pixel, {}};
        const rendercore::GraphicsPipelineId pipeline = context.pipelines.RequestNow(request);
        pass->m_pipelines.push_back(pipeline);
        if (context.pipelines.GetStatus(pipeline) != rendercore::PipelineStatus::Ready)
        {
            REALITY_LOG(LogRenderer, Error, "The pipeline of the lighting of {} could not be created", base->m_name);
            return nullptr;
        }
    }
    return pass;
}

LightingConstants LightingPass::MakeConstants(std::span<const DirectionalLightProxy> lights, float exposure,
                                              std::optional<std::size_t> shadowed)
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
        if (shadowed && brightest[i] == &lights[*shadowed])
        {
            constants.shadowedDirectionalLight = static_cast<std::uint32_t>(i);
        }
    }
    constants.directionalLightCount = static_cast<std::uint32_t>(count);
    return constants;
}

void LightingPass::AddPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const LightingInputs& inputs,
                           std::span<const std::uint32_t> shadingModels)
{
    REALITY_ASSERT(inputs.lightGrid.IsValid() && inputs.sunVisibility != rendercore::RdgTextureId::Invalid);
    if (!inputs.lightGrid.IsValid())
    {
        return;
    }
    m_shadingModels.assign(shadingModels.begin(), shadingModels.end());
    m_lighting = MakeConstants(inputs.directionalLights, inputs.exposure, inputs.shadowedLight);
    m_environment = inputs.environment;

    const auto textures = GetTextures(gbuffer);
    rendercore::RdgPassBuilder pass = graph.AddPass("Lighting", rendercore::RdgPassKind::Raster);
    for (const rendercore::RdgTextureId texture : textures)
    {
        pass.Read(texture, rendercore::RdgAccess::PixelShaderRead);
    }
    const LightingBindings::Inputs lighting = LightingBindings::DeclareReads(pass, inputs);
    pass.Read(inputs.sunVisibility, rendercore::RdgAccess::PixelShaderRead);
    pass.Color({.texture = gbuffer.sceneColor, .load = rendercore::RdgLoad::Keep});
    pass.Depth({.texture = gbuffer.depth, .load = rendercore::RdgLoad::Keep, .isReadOnly = true});
    pass.Execute([this, textures, lighting, sunVisibility = inputs.sunVisibility](const rendercore::RdgPassContext& context) {
        nvrhi::BindingSetDesc desc;
        desc.addItem(nvrhi::BindingSetItem::ConstantBuffer(kViewSlot, m_viewBuffer));
        std::uint32_t slot = kFirstTextureSlot;
        for (const rendercore::RdgTextureId texture : textures)
        {
            desc.addItem(nvrhi::BindingSetItem::Texture_SRV(slot++, &context.GetTexture(texture)));
        }
        LightingBindings::AddSetItems(desc, kLightingSlot, context, m_resources, lighting);
        desc.addItem(nvrhi::BindingSetItem::Texture_SRV(kSunVisibilitySlot, &context.GetTexture(sunVisibility)));
        desc.addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(LightingPassConstants)));
        nvrhi::IBindingSet* const set = m_context.bindingSets.Get(desc, *m_layout);
        if (set == nullptr)
        {
            return;
        }

        nvrhi::ICommandList& commands = context.GetCommandList();
        commands.writeBuffer(m_resources.lighting, &m_lighting, sizeof(m_lighting));
        commands.writeBuffer(m_resources.environment, &m_environment, sizeof(m_environment));
        nvrhi::IFramebuffer& framebuffer = context.GetFramebuffer();
        nvrhi::GraphicsState state;
        state.framebuffer = &framebuffer;
        state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
        state.bindings.push_back(set);
        for (const std::uint32_t shadingModel : m_shadingModels)
        {
            state.pipeline = m_context.pipelines.Get(m_pipelines[shadingModel]);
            if (state.pipeline == nullptr)
            {
                continue;
            }
            commands.setGraphicsState(state);
            const LightingPassConstants constants{shadingModel};
            commands.setPushConstants(&constants, sizeof(constants));
            commands.draw(nvrhi::DrawArguments().setVertexCount(3));
        }
    });
}

} // namespace reality::renderer
