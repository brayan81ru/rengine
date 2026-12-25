#include "Preview/TexturePreviewPass.h"

#include "RendererContext.h"
#include "Resources/BindingLayoutCache.h"
#include "Resources/TextureResources.h"
#include "ShaderTypes/TexturePreviewConstants.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderer/Preview/TexturePreviewProxy.h>
#include <ShaderLayouts/Preview/TexturePreview.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::Preview::TexturePreview::TexturePreviewConstants::Matches<TexturePreviewConstants>());

// The bindings of Shaders/Preview/TexturePreview.hlsl.
constexpr std::uint32_t kTextureSlot = 0;
constexpr std::uint32_t kSamplerSlot = 1;
constexpr std::uint32_t kPushConstantsSlot = 2;

// IEC 61966-2-1, as Shaders/Common/Srgb.hlsli.
float EncodeSrgb(float value) noexcept
{
    return value <= 0.0031308f ? value * 12.92f : 1.055f * std::pow(value, 1.0f / 2.4f) - 0.055f;
}

// A clear writes what a shader would: only the formats that are sRGB encode it.
nvrhi::Color GetClearColor(const glm::vec3& linear, bool isOutputSrgb) noexcept
{
    const glm::vec3 color = glm::clamp(linear, 0.0f, 1.0f);
    return isOutputSrgb ? nvrhi::Color(color.r, color.g, color.b, 1.0f)
                        : nvrhi::Color(EncodeSrgb(color.r), EncodeSrgb(color.g), EncodeSrgb(color.b), 1.0f);
}

} // namespace

TexturePreviewPass::TexturePreviewPass(const RendererContext& context, nvrhi::Format outputFormat) noexcept
    : m_context(context)
    , m_outputFormat(outputFormat)
{
}

std::unique_ptr<TexturePreviewPass> TexturePreviewPass::Create(const RendererContext& context,
                                                               nvrhi::Format outputFormat)
{
    std::unique_ptr<TexturePreviewPass> pass(new TexturePreviewPass(context, outputFormat));
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::Pixel;
    desc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(kTextureSlot))
        .addItem(nvrhi::BindingLayoutItem::Sampler(kSamplerSlot))
        .addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(TexturePreviewConstants)));
    pass->m_layout = BindingLayoutCache::GetOrCreate(context, desc);
    if (!pass->m_layout)
    {
        return nullptr;
    }

    rendercore::GraphicsPipelineRequest request;
    request.vertexShader = {"Preview/TexturePreview", "mainVS", nvrhi::ShaderType::Vertex, {}};
    request.pixelShader = rendercore::ShaderKey{"Preview/TexturePreview", "mainPS", nvrhi::ShaderType::Pixel, {}};
    request.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    request.renderState.depthStencilState.depthTestEnable = false;
    request.renderState.depthStencilState.depthWriteEnable = false;
    request.bindingLayouts.push_back(pass->m_layout);
    request.framebufferInfo.addColorFormat(outputFormat);
    pass->m_pipeline.SetRequest(std::move(request));
    return pass;
}

void TexturePreviewPass::AddPass(rendercore::RenderGraph& graph, const TextureResources& textures,
                                 const TexturePreviewProxy& preview, rendercore::RdgTextureId output)
{
    REALITY_ASSERT(preview.channel < TexturePreviewChannel::Count);
    REALITY_ASSERT(preview.size.x > 0.0f && preview.size.y > 0.0f);

    const bool isOutputSrgb = nvrhi::getFormatInfo(m_outputFormat).isSRGB;
    const GpuTexture* const found = textures.Find(preview.texture);
    nvrhi::TextureHandle texture;
    if (found != nullptr && found->texture->getDesc().dimension == nvrhi::TextureDimension::Texture2D
        && m_pipeline.Prepare(m_context.pipelines))
    {
        texture = found->texture;
    }

    rendercore::RdgPassBuilder pass = graph.AddPass("TexturePreview", rendercore::RdgPassKind::Raster);
    pass.Color({.texture = output,
                .load = rendercore::RdgLoad::Clear,
                .clearColor = GetClearColor(preview.background, isOutputSrgb)});
    if (!texture)
    {
        pass.Execute([](const rendercore::RdgPassContext&) {});
        return;
    }

    const nvrhi::TextureDesc& textureDesc = texture->getDesc();
    const nvrhi::FormatInfo& format = nvrhi::getFormatInfo(textureDesc.format);
    TexturePreviewConstants constants;
    constants.origin = preview.origin;
    constants.inverseSize = 1.0f / preview.size;
    constants.background = preview.background;
    constants.exposure = std::exp2(preview.exposureStops);
    constants.channel = static_cast<std::uint32_t>(preview.channel);
    constants.isColor = format.isSRGB || format.kind == nvrhi::FormatKind::Float ? 1u : 0u;
    constants.isTiled = preview.isTiled ? 1u : 0u;
    constants.isOutputSrgb = isOutputSrgb ? 1u : 0u;

    nvrhi::SamplerDesc samplerDesc;
    samplerDesc.setAllFilters(preview.isLinearFiltered);
    samplerDesc.setAllAddressModes(preview.isTiled ? nvrhi::SamplerAddressMode::Wrap
                                                   : nvrhi::SamplerAddressMode::Clamp);
    nvrhi::SamplerHandle sampler = m_context.samplers.Get(samplerDesc);
    const nvrhi::TextureSubresourceSet mip(std::min(preview.mip, textureDesc.mipLevels - 1), 1, 0, 1);

    pass.Execute([this, texture, sampler, mip, constants](const rendercore::RdgPassContext& context) {
        nvrhi::IGraphicsPipeline* const pipeline = m_pipeline.Get(m_context.pipelines);
        if (!sampler || pipeline == nullptr)
        {
            return;
        }
        nvrhi::BindingSetDesc desc;
        desc.addItem(nvrhi::BindingSetItem::Texture_SRV(kTextureSlot, texture, nvrhi::Format::UNKNOWN, mip))
            .addItem(nvrhi::BindingSetItem::Sampler(kSamplerSlot, sampler))
            .addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(constants)));
        nvrhi::IBindingSet* const set = m_context.bindingSets.Get(desc, *m_layout);
        if (set == nullptr)
        {
            return;
        }

        nvrhi::IFramebuffer& framebuffer = context.GetFramebuffer();
        nvrhi::GraphicsState state;
        state.pipeline = pipeline;
        state.framebuffer = &framebuffer;
        state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
        state.bindings.push_back(set);
        nvrhi::ICommandList& commands = context.GetCommandList();
        commands.setGraphicsState(state);
        commands.setPushConstants(&constants, sizeof(constants));
        commands.draw(nvrhi::DrawArguments().setVertexCount(3));
    });
}

} // namespace reality::renderer
