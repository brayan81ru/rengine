#include "QuadRenderer.h"

#include "SandboxLog.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <ShaderLayouts/Sandbox/Quad.h>

#include <cstdint>

namespace reality::sandbox
{

namespace
{

struct QuadConstants
{
    float rect[4]; // Normalized device coordinates: left, top, width, height (downwards).
    std::uint32_t textureIndex;
    float border;
};
static_assert(shaderlayout::Sandbox::Quad::Quad::Matches<QuadConstants>());

} // namespace

QuadRenderer::QuadRenderer(rendercore::PipelineLibrary& pipelines, const rhi::BindlessTables& tables) noexcept
    : m_pipelines(pipelines)
    , m_tables(tables)
{
}

std::unique_ptr<QuadRenderer> QuadRenderer::Create(rhi::Device& device, rendercore::PipelineLibrary& pipelines,
                                                   const rhi::BindlessTables& tables,
                                                   rhi::SamplerCache& samplers, nvrhi::Format colorFormat)
{
    nvrhi::IDevice& nvrhiDevice = device.GetNvrhi();
    const nvrhi::SamplerHandle sampler = samplers.Get(
        nvrhi::SamplerDesc().setAllAddressModes(nvrhi::SamplerAddressMode::Clamp));
    if (!sampler)
    {
        return nullptr;
    }

    nvrhi::BindingLayoutDesc layoutDesc;
    layoutDesc.visibility = nvrhi::ShaderType::AllGraphics;
    // The slots are the bindings of the shader.
    layoutDesc.bindingOffsets.shaderResource = 0;
    layoutDesc.bindingOffsets.sampler = 0;
    layoutDesc.bindingOffsets.constantBuffer = 0;
    layoutDesc.bindingOffsets.unorderedAccess = 0;
    layoutDesc.addItem(nvrhi::BindingLayoutItem::Sampler(0))
        .addItem(nvrhi::BindingLayoutItem::PushConstants(0, sizeof(QuadConstants)));
    const nvrhi::BindingLayoutHandle layout = nvrhiDevice.createBindingLayout(layoutDesc);
    if (!layout)
    {
        return nullptr;
    }

    std::unique_ptr<QuadRenderer> renderer(new QuadRenderer(pipelines, tables));
    nvrhi::BindingSetDesc setDesc;
    setDesc.addItem(nvrhi::BindingSetItem::Sampler(0, sampler))
        .addItem(nvrhi::BindingSetItem::PushConstants(0, sizeof(QuadConstants)));
    renderer->m_bindings = nvrhiDevice.createBindingSet(setDesc, layout);

    rendercore::GraphicsPipelineRequest request;
    request.vertexShader = {"Sandbox/Quad", "mainVS", nvrhi::ShaderType::Vertex, {}};
    request.pixelShader = rendercore::ShaderKey{"Sandbox/Quad", "mainPS", nvrhi::ShaderType::Pixel, {}};
    request.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    request.renderState.depthStencilState.depthTestEnable = false;
    request.renderState.depthStencilState.depthWriteEnable = false;
    tables.AddLayouts(request.bindingLayouts);
    request.bindingLayouts.push_back(layout);
    request.framebufferInfo.addColorFormat(colorFormat);
    // The first frame needs it, and there is nothing to draw in its place.
    renderer->m_pipeline = pipelines.RequestNow(request);

    if (!renderer->m_bindings ||
        pipelines.GetStatus(renderer->m_pipeline) != rendercore::PipelineStatus::Ready)
    {
        REALITY_LOG(LogSandbox, Error, "The pipeline of the quads could not be created");
        return nullptr;
    }
    return renderer;
}

void QuadRenderer::Draw(nvrhi::ICommandList& commands, nvrhi::IFramebuffer& framebuffer,
                        rhi::Extent2D windowSize, const ScreenRect& rect, rhi::BindlessTextureIndex texture,
                        float border)
{
    nvrhi::IGraphicsPipeline* const pipeline = m_pipelines.Get(m_pipeline);
    if (windowSize.IsEmpty() || pipeline == nullptr)
    {
        return;
    }
    const glm::vec2 toNdc = 2.0f / glm::vec2(static_cast<float>(windowSize.width),
                                             static_cast<float>(windowSize.height));
    // NVRHI flips the viewport of Vulkan: +Y is up, as in Direct3D.
    const QuadConstants constants{{rect.position.x * toNdc.x - 1.0f, 1.0f - rect.position.y * toNdc.y,
                                   rect.size.x * toNdc.x, rect.size.y * toNdc.y},
                                  static_cast<std::uint32_t>(texture),
                                  border};

    nvrhi::GraphicsState state;
    state.pipeline = pipeline;
    state.framebuffer = &framebuffer;
    state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
    m_tables.AddSets(state.bindings);
    state.bindings.push_back(m_bindings);
    commands.setGraphicsState(state);
    commands.setPushConstants(&constants, sizeof(constants));
    commands.draw(nvrhi::DrawArguments().setVertexCount(6));
}

} // namespace reality::sandbox
