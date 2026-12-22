#include "QuadRenderer.h"

#include "SandboxLog.h"

#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Resources/SamplerCache.h>

#include <cstdint>

namespace reality::sandbox
{

namespace
{

// It must match Quad.hlsl.
struct QuadConstants
{
    float rect[4]; // Normalized device coordinates: left, top, width, height (downwards).
    std::uint32_t textureIndex;
    float border;
};

nvrhi::ShaderHandle LoadShader(nvrhi::IDevice& device, const std::filesystem::path& directory,
                               const char* file, nvrhi::ShaderType type, const char* entry)
{
    const std::filesystem::path path = directory / "Sandbox" / file;
    const auto code = core::FileSystem::ReadBinary(path);
    if (!code || code->empty())
    {
        REALITY_LOG(LogSandbox, Error, "The shader {} could not be read", file);
        return nullptr;
    }
    return device.createShader(nvrhi::ShaderDesc().setShaderType(type).setEntryName(entry), code->data(),
                               code->size());
}

} // namespace

QuadRenderer::QuadRenderer(const rhi::BindlessTables& tables) noexcept
    : m_tables(tables)
{
}

std::unique_ptr<QuadRenderer> QuadRenderer::Create(rhi::Device& device, const rhi::BindlessTables& tables,
                                                   rhi::SamplerCache& samplers, nvrhi::Format colorFormat,
                                                   const std::filesystem::path& shaderDirectory)
{
    nvrhi::IDevice& nvrhiDevice = device.GetNvrhi();
    const nvrhi::ShaderHandle vertexShader = LoadShader(nvrhiDevice, shaderDirectory, "Quad.mainVS.spv",
                                                        nvrhi::ShaderType::Vertex, "mainVS");
    const nvrhi::ShaderHandle pixelShader = LoadShader(nvrhiDevice, shaderDirectory, "Quad.mainPS.spv",
                                                       nvrhi::ShaderType::Pixel, "mainPS");
    const nvrhi::SamplerHandle sampler = samplers.Get(
        nvrhi::SamplerDesc().setAllAddressModes(nvrhi::SamplerAddressMode::Clamp));
    if (!vertexShader || !pixelShader || !sampler)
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

    std::unique_ptr<QuadRenderer> renderer(new QuadRenderer(tables));
    nvrhi::BindingSetDesc setDesc;
    setDesc.addItem(nvrhi::BindingSetItem::Sampler(0, sampler))
        .addItem(nvrhi::BindingSetItem::PushConstants(0, sizeof(QuadConstants)));
    renderer->m_bindings = nvrhiDevice.createBindingSet(setDesc, layout);

    nvrhi::GraphicsPipelineDesc pipelineDesc;
    pipelineDesc.VS = vertexShader;
    pipelineDesc.PS = pixelShader;
    pipelineDesc.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    pipelineDesc.renderState.depthStencilState.depthTestEnable = false;
    pipelineDesc.renderState.depthStencilState.depthWriteEnable = false;
    tables.AddLayouts(pipelineDesc.bindingLayouts);
    pipelineDesc.bindingLayouts.push_back(layout);
    nvrhi::FramebufferInfo framebufferInfo;
    framebufferInfo.addColorFormat(colorFormat);
    renderer->m_pipeline = nvrhiDevice.createGraphicsPipeline(pipelineDesc, framebufferInfo);

    if (!renderer->m_bindings || !renderer->m_pipeline)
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
    if (windowSize.IsEmpty())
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
    state.pipeline = m_pipeline;
    state.framebuffer = &framebuffer;
    state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
    m_tables.AddSets(state.bindings);
    state.bindings.push_back(m_bindings);
    commands.setGraphicsState(state);
    commands.setPushConstants(&constants, sizeof(constants));
    commands.draw(nvrhi::DrawArguments().setVertexCount(6));
}

} // namespace reality::sandbox
