#include <RealityRenderer/Startup/StartupScreen.h>

#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/StartupScreenConstants.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderer/Startup/StartupScreenProxy.h>
#include <ShaderLayouts/Startup/StartupScreen.h>

#include <algorithm>
#include <cstdint>
#include <utility>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::Startup::StartupScreen::StartupScreenConstants::Matches<StartupScreenConstants>());

// The bindings of Shaders/Startup/StartupScreen.hlsl.
constexpr std::uint32_t kBackgroundSlot = 0;
constexpr std::uint32_t kLogoSlot = 1;
constexpr std::uint32_t kSamplerSlot = 2;
constexpr std::uint32_t kPushConstantsSlot = 3;

glm::vec2 GetExtent(const nvrhi::TextureDesc& desc) noexcept
{
    return {static_cast<float>(desc.width), static_cast<float>(desc.height)};
}

StartupScreenConstants MakeConstants(const StartupScreenProxy& proxy, const nvrhi::TextureDesc& output)
{
    const StartupScreenStyle& style = proxy.style;
    const glm::vec2 extent = GetExtent(output);
    StartupScreenConstants constants;
    constants.backgroundColor = style.backgroundColor;
    constants.trackColor = style.trackColor;
    constants.barColor = style.barColor;
    // At least two pixels, so that it is seen in a small window.
    constants.barRect = {0.5f * extent.x, style.barPosition * extent.y, 0.5f * style.barWidth * extent.x,
                         std::max(0.5f * style.barHeight * extent.y, 1.0f)};
    constants.outputExtent = extent;
    if (proxy.logo)
    {
        const glm::vec2 size = GetExtent(proxy.logo->getDesc());
        // A wide logo is limited by the width.
        const float scale = std::min(style.logoHeight * extent.y / size.y, extent.x / size.x);
        constants.logoRect = {0.5f * extent.x, style.logoPosition * extent.y, 0.5f * scale * size.x,
                              0.5f * scale * size.y};
        constants.hasLogo = constants.logoRect.z > 0.0f && constants.logoRect.w > 0.0f ? 1u : 0u;
    }
    if (proxy.background)
    {
        const glm::vec2 size = GetExtent(proxy.background->getDesc());
        const float aspect = (extent.x * size.y) / (extent.y * size.x); // Of the output relative to the image.
        constants.backgroundScale = {std::min(aspect, 1.0f), std::min(1.0f / aspect, 1.0f)};
        constants.hasBackground = 1;
    }
    constants.progress = std::clamp(proxy.progress, 0.0f, 1.0f);
    constants.isOutputSrgb = nvrhi::getFormatInfo(output.format).isSRGB ? 1u : 0u;
    return constants;
}

} // namespace

struct StartupScreen::Impl
{
    Impl(rhi::Device& device, rendercore::PipelineLibrary& usedPipelines)
        : pipelines(usedPipelines)
        , samplers(device)
        , bindingSets(device)
    {
    }

    void Draw(const rendercore::RdgPassContext& context, const StartupScreenProxy& proxy,
              rendercore::RdgTextureId output)
    {
        const StartupScreenConstants constants = MakeConstants(proxy, context.GetTexture(output).getDesc());
        nvrhi::BindingSetDesc desc;
        desc.addItem(nvrhi::BindingSetItem::Texture_SRV(kBackgroundSlot, proxy.background ? proxy.background : noImage))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kLogoSlot, proxy.logo ? proxy.logo : noImage))
            .addItem(nvrhi::BindingSetItem::Sampler(kSamplerSlot, linearClamp))
            .addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(constants)));
        nvrhi::IBindingSet* const set = bindingSets.Get(desc, *layout);
        nvrhi::IGraphicsPipeline* const usedPipeline = pipelines.Get(pipeline);
        if (set == nullptr || usedPipeline == nullptr)
        {
            return;
        }
        nvrhi::IFramebuffer& framebuffer = context.GetFramebuffer();
        nvrhi::GraphicsState state;
        state.pipeline = usedPipeline;
        state.framebuffer = &framebuffer;
        state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
        state.bindings.push_back(set);
        nvrhi::ICommandList& commands = context.GetCommandList();
        commands.setGraphicsState(state);
        commands.setPushConstants(&constants, sizeof(constants));
        commands.draw(nvrhi::DrawArguments().setVertexCount(3));
    }

    rendercore::PipelineLibrary& pipelines;
    rhi::SamplerCache samplers;
    rendercore::BindingSetCache bindingSets;
    nvrhi::SamplerHandle linearClamp;
    nvrhi::TextureHandle noImage; // The shader does not read it.
    nvrhi::BindingLayoutHandle layout;
    rendercore::GraphicsPipelineId pipeline = rendercore::GraphicsPipelineId::Invalid;
};

StartupScreen::StartupScreen(std::unique_ptr<Impl> impl) noexcept
    : m_impl(std::move(impl))
{
}

StartupScreen::~StartupScreen() = default;

std::unique_ptr<StartupScreen> StartupScreen::Create(rhi::Device& device, rendercore::PipelineLibrary& pipelines,
                                                     nvrhi::Format outputFormat)
{
    auto impl = std::make_unique<Impl>(device, pipelines);
    nvrhi::SamplerDesc sampler;
    sampler.setAllFilters(true);
    sampler.setAllAddressModes(nvrhi::SamplerAddressMode::Clamp);
    impl->linearClamp = impl->samplers.Get(sampler);

    nvrhi::TextureDesc image;
    image.format = nvrhi::Format::RGBA8_UNORM;
    image.debugName = "StartupScreenNoImage";
    image.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    impl->noImage = GpuFactory::CreateTexture(device, image);

    nvrhi::BindingLayoutDesc layout;
    layout.visibility = nvrhi::ShaderType::Pixel;
    layout.addItem(nvrhi::BindingLayoutItem::Texture_SRV(kBackgroundSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kLogoSlot))
        .addItem(nvrhi::BindingLayoutItem::Sampler(kSamplerSlot))
        .addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(StartupScreenConstants)));
    impl->layout = GpuFactory::CreateLayout(device, layout);
    const nvrhi::CommandListHandle commands = device.GetNvrhi().createCommandList();
    if (!impl->linearClamp || !impl->noImage || !impl->layout || !commands)
    {
        REALITY_LOG(LogRenderer, Error, "The resources of the startup screen could not be created");
        return nullptr;
    }
    // Although the shader does not read it, it must have the layout of what can be read.
    const std::uint32_t texel = 0;
    commands->open();
    commands->writeTexture(impl->noImage, 0, 0, &texel, sizeof(texel));
    commands->close();
    device.GetNvrhi().executeCommandList(commands);

    rendercore::GraphicsPipelineRequest request;
    request.vertexShader = {"Startup/StartupScreen", "mainVS", nvrhi::ShaderType::Vertex, {}};
    request.pixelShader = rendercore::ShaderKey{"Startup/StartupScreen", "mainPS", nvrhi::ShaderType::Pixel, {}};
    request.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    request.renderState.depthStencilState.depthTestEnable = false;
    request.renderState.depthStencilState.depthWriteEnable = false;
    request.bindingLayouts.push_back(impl->layout);
    request.framebufferInfo.addColorFormat(outputFormat);
    impl->pipeline = pipelines.RequestNow(request);
    if (pipelines.GetStatus(impl->pipeline) != rendercore::PipelineStatus::Ready)
    {
        return nullptr; // The library has logged why.
    }
    return std::unique_ptr<StartupScreen>(new StartupScreen(std::move(impl)));
}

void StartupScreen::AddPass(rendercore::RenderGraph& graph, const StartupScreenProxy& proxy,
                            rendercore::RdgTextureId output)
{
    m_impl->bindingSets.BeginFrame();
    rendercore::RdgPassBuilder pass = graph.AddPass("StartupScreen", rendercore::RdgPassKind::Raster);
    pass.Color({.texture = output, .load = rendercore::RdgLoad::Discard});
    pass.Execute([impl = m_impl.get(), proxy, output](const rendercore::RdgPassContext& context) {
        impl->Draw(context, proxy, output);
    });
}

} // namespace reality::renderer
