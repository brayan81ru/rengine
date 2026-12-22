#include "SandboxRenderer.h"

#include "BackgroundColor.h"
#include "QuadRenderer.h"
#include "SandboxLayout.h"
#include "TextureGallery.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRHI/Swapchain/Swapchain.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderCore/Shaders/ShaderDirectory.h>
#include <RealityRenderCore/Shaders/ShaderLibrary.h>

namespace reality::sandbox
{

namespace
{

core::CVar<float> CVarThumbnailBorder("sys.Sandbox.Thumbnail.Border", 0.06f,
                                      "Frame of the selected thumbnail, as a fraction of its side.");

} // namespace

SandboxRenderer::SandboxRenderer(rhi::Device& device) noexcept
    : m_device(device)
{
}

SandboxRenderer::~SandboxRenderer() = default;

std::unique_ptr<SandboxRenderer> SandboxRenderer::Create(rhi::Device& device, nvrhi::Format colorFormat,
                                                         const std::filesystem::path& shaderDirectory)
{
    std::unique_ptr<SandboxRenderer> renderer(new SandboxRenderer(device));
    renderer->m_samplers = std::make_unique<rhi::SamplerCache>(device);
    renderer->m_tables = rhi::BindlessTables::Create(device);
    if (!renderer->m_tables)
    {
        return nullptr;
    }
    renderer->m_gallery = TextureGallery::Create(device, *renderer->m_tables);
    renderer->m_shaderSource = std::make_unique<rendercore::ShaderDirectory>(shaderDirectory);
    renderer->m_shaders = std::make_unique<rendercore::ShaderLibrary>(device, *renderer->m_shaderSource);
    renderer->m_pipelines = std::make_unique<rendercore::PipelineLibrary>(device, *renderer->m_shaders);
    renderer->m_quads = QuadRenderer::Create(device, *renderer->m_pipelines, *renderer->m_tables,
                                             *renderer->m_samplers, colorFormat);
    renderer->m_commands = device.GetNvrhi().createCommandList();
    if (!renderer->m_gallery || !renderer->m_quads || !renderer->m_commands)
    {
        return nullptr;
    }
    return renderer;
}

std::uint32_t SandboxRenderer::GetTextureCount() const noexcept
{
    return m_gallery->GetCount();
}

std::uint32_t SandboxRenderer::GetTextureIndex(std::uint32_t number) const
{
    return static_cast<std::uint32_t>(m_gallery->GetIndex(number));
}

void SandboxRenderer::BeginFrame(const rhi::FramesInFlight& frames)
{
    m_tables->BeginFrame(frames);
}

nvrhi::IFramebuffer* SandboxRenderer::GetFramebuffer(const rhi::Swapchain& swapchain)
{
    if (m_generation != swapchain.GetGeneration())
    {
        m_generation = swapchain.GetGeneration();
        m_framebuffers.clear();
    }
    nvrhi::ITexture* backBuffer = swapchain.GetBackBuffer();
    nvrhi::FramebufferHandle& framebuffer = m_framebuffers[backBuffer];
    if (!framebuffer)
    {
        framebuffer = m_device.GetNvrhi().createFramebuffer(
            nvrhi::FramebufferDesc().addColorAttachment(backBuffer));
    }
    return framebuffer;
}

void SandboxRenderer::Draw(const rhi::Swapchain& swapchain, rhi::Extent2D windowSize,
                           const SandboxState& state)
{
    nvrhi::IFramebuffer* const framebuffer = GetFramebuffer(swapchain);
    const glm::vec3 color = BackgroundColor::ToLinear(state.hue, state.saturation, state.brightness);

    m_commands->open();
    m_commands->clearTextureFloat(swapchain.GetBackBuffer(), nvrhi::AllSubresources,
                                  nvrhi::Color(color.x, color.y, color.z, 1.0f));
    if (framebuffer != nullptr)
    {
        const SandboxLayout layout(windowSize, m_gallery->GetCount(), state);
        m_quads->Draw(*m_commands, *framebuffer, windowSize, layout.GetImage(),
                      m_gallery->GetIndex(state.selected));
        for (std::uint32_t i = 0; i < m_gallery->GetCount(); ++i)
        {
            const float border = i == state.selected ? CVarThumbnailBorder.Get() : 0.0f;
            m_quads->Draw(*m_commands, *framebuffer, windowSize, layout.GetThumbnails()[i],
                          m_gallery->GetIndex(i), border);
        }
    }
    m_commands->close();
    m_device.GetNvrhi().executeCommandList(m_commands);
}

} // namespace reality::sandbox
