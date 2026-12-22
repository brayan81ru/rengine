#include "SandboxRenderer.h"

#include "BackgroundColor.h"
#include "FrameCapture.h"
#include "QuadRenderer.h"
#include "SandboxLayout.h"
#include "SandboxLog.h"
#include "SandboxProxy.h"
#include "SandboxShaders.h"
#include "TextureGallery.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRHI/Swapchain/Swapchain.h>
#include <RealityRenderCore/RDG/RdgCompileOptions.h>
#include <RealityRenderCore/RDG/RdgCompiler.h>
#include <RealityRenderCore/RDG/RdgExecutor.h>
#include <RealityRenderCore/RDG/RdgGpuTimer.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Transient/TransientResourcePool.h>
#include <RealityRenderer/ImGui/ImGuiProxy.h>
#include <RealityRenderer/ImGui/ImGuiRenderer.h>
#include <RealityRenderer/Renderer/SceneRenderer.h>

namespace reality::sandbox
{

namespace
{

core::CVar<float> CVarThumbnailBorder("sys.Sandbox.Thumbnail.Border", 0.06f,
                                      "Frame of the selected thumbnail, as a fraction of its side.");

constexpr std::uint64_t kKibibyte = 1024;

} // namespace

SandboxRenderer::SandboxRenderer(rhi::Device& device) noexcept
    : m_device(device)
{
}

SandboxRenderer::~SandboxRenderer() = default;

std::unique_ptr<SandboxRenderer> SandboxRenderer::Create(rhi::Device& device, nvrhi::Format colorFormat,
                                                         const std::filesystem::path& shaderDirectory,
                                                         core::ThreadPool& workers)
{
    std::unique_ptr<SandboxRenderer> renderer(new SandboxRenderer(device));
    renderer->m_samplers = std::make_unique<rhi::SamplerCache>(device);
    renderer->m_tables = rhi::BindlessTables::Create(device);
    if (!renderer->m_tables)
    {
        return nullptr;
    }
    renderer->m_gallery = TextureGallery::Create(device, *renderer->m_tables);
    renderer->m_shaders = std::make_unique<SandboxShaders>(device, shaderDirectory, workers);
    renderer->m_quads = QuadRenderer::Create(device, renderer->m_shaders->GetPipelines(), *renderer->m_tables,
                                             *renderer->m_samplers, colorFormat);
    renderer->m_scene = renderer::SceneRenderer::Create(device, renderer->m_shaders->GetPipelines(),
                                                        *renderer->m_tables, *renderer->m_samplers, colorFormat);
    renderer->m_imgui = renderer::ImGuiRenderer::Create(device, renderer->m_shaders->GetPipelines(),
                                                        *renderer->m_tables, *renderer->m_samplers, colorFormat);
    renderer->m_capture = std::make_unique<FrameCapture>(device);
    renderer->m_transients = std::make_unique<rendercore::TransientResourcePool>(device);
    renderer->m_graph = std::make_unique<rendercore::RenderGraph>();
    renderer->m_compiler = std::make_unique<rendercore::RdgCompiler>();
    renderer->m_timer = std::make_unique<rendercore::RdgGpuTimer>(device);
    renderer->m_executor = std::make_unique<rendercore::RdgExecutor>(device, *renderer->m_transients,
                                                                     renderer->m_timer.get());
    renderer->m_commands = device.GetNvrhi().createCommandList();
    if (!renderer->m_gallery || !renderer->m_quads || !renderer->m_scene || !renderer->m_imgui
        || !renderer->m_commands)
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
    m_shaders->Update();
    m_capture->Poll();
}

bool SandboxRenderer::ApplyAssets(const renderer::SceneAssetUpdates& updates)
{
    return m_scene->ApplyAssets(updates);
}

bool SandboxRenderer::ApplyTextures(const renderer::ImGuiProxy& proxy)
{
    return m_imgui->ApplyTextures(proxy);
}

std::span<const rendercore::RdgGroupTiming> SandboxRenderer::GetGpuTimings() const noexcept
{
    return m_timer->GetTimings();
}

const renderer::SceneRendererStats& SandboxRenderer::GetSceneStats() const noexcept
{
    return m_scene->GetStats();
}

void SandboxRenderer::FinishCapture()
{
    m_capture->Poll();
}

void SandboxRenderer::ReleaseSwapchainResources()
{
    m_executor->ReleaseFramebuffers();
    m_generation = 0;
}

void SandboxRenderer::DeclarePasses(const rhi::Swapchain& swapchain, const SandboxProxy& proxy, bool isCaptured)
{
    const rhi::Extent2D extent = swapchain.GetExtent();
    // The format of the back buffer, so that the pipelines and a plain copy work.
    const rendercore::RdgTextureDesc screenDesc{
        .width = extent.width, .height = extent.height, .format = swapchain.GetFormat()};
    const bool isScene = proxy.state.view == SandboxView::Scene;

    m_graph->Reset();
    const rendercore::RdgTextureId backBuffer =
        m_graph->ImportTexture("BackBuffer", *swapchain.GetBackBuffer());
    // The 3D scene draws straight into the back buffer, unless the frame has to be read back.
    const rendercore::RdgTextureId target =
        isScene && !isCaptured ? backBuffer : m_graph->CreateTexture("Screen", screenDesc);
    if (isScene)
    {
        DeclareScene(proxy, target);
    }
    else
    {
        Declare2D(proxy.windowSize, proxy.state, target);
    }
    if (isCaptured)
    {
        m_capture->AddPass(*m_graph, target);
    }
    m_imgui->AddPass(*m_graph, proxy.imgui, target);
    if (target != backBuffer)
    {
        m_graph->AddPass("Composite", rendercore::RdgPassKind::Copy)
            .Read(target, rendercore::RdgAccess::CopyRead)
            .Write(backBuffer, rendercore::RdgAccess::CopyWrite, rendercore::RdgLoad::Discard)
            .Execute([target, backBuffer](const rendercore::RdgPassContext& context) {
                context.GetCommandList().copyTexture(&context.GetTexture(backBuffer), nvrhi::TextureSlice(),
                                                     &context.GetTexture(target), nvrhi::TextureSlice());
            });
    }
}

void SandboxRenderer::DeclareScene(const SandboxProxy& proxy, rendercore::RdgTextureId target)
{
    if (!m_scene->AddPasses(*m_graph, proxy.scene, target))
    {
        // Without a camera there is nothing to draw, but the screen must be written.
        m_graph->AddPass("NoCamera", rendercore::RdgPassKind::Raster)
            .Color({.texture = target, .load = rendercore::RdgLoad::Clear, .clearColor = nvrhi::Color(0.0f)})
            .Execute([](const rendercore::RdgPassContext&) {});
    }
    m_scene->AddUiPass(*m_graph, proxy.scene.ui, target);
}

void SandboxRenderer::Declare2D(rhi::Extent2D windowSize, const SandboxState& state,
                                rendercore::RdgTextureId target)
{
    const glm::vec3 color = BackgroundColor::ToLinear(state.hue, state.saturation, state.brightness);
    // state is the one of the proxy of this frame, which outlives the execution of the graph.
    m_graph->AddPass("2D", rendercore::RdgPassKind::Raster)
        .Color({.texture = target,
                .load = rendercore::RdgLoad::Clear,
                .clearColor = nvrhi::Color(color.x, color.y, color.z, 1.0f)})
        .Execute([this, windowSize, &state](const rendercore::RdgPassContext& context) {
            Draw2D(context.GetCommandList(), context.GetFramebuffer(), windowSize, state);
        });
}

void SandboxRenderer::Draw2D(nvrhi::ICommandList& commands, nvrhi::IFramebuffer& framebuffer,
                                rhi::Extent2D windowSize, const SandboxState& state)
{
    const SandboxLayout layout(windowSize, m_gallery->GetCount(), state);
    m_quads->Draw(commands, framebuffer, windowSize, layout.GetImage(), m_gallery->GetIndex(state.selected));
    for (std::uint32_t i = 0; i < m_gallery->GetCount(); ++i)
    {
        const float border = i == state.selected ? CVarThumbnailBorder.Get() : 0.0f;
        m_quads->Draw(commands, framebuffer, windowSize, layout.GetThumbnails()[i], m_gallery->GetIndex(i),
                      border);
    }
}

bool SandboxRenderer::Draw(const rhi::Swapchain& swapchain, const SandboxProxy& proxy)
{
    const bool isFirstGraph = m_generation == 0;
    if (m_generation != swapchain.GetGeneration())
    {
        m_executor->ReleaseFramebuffers();
        m_generation = swapchain.GetGeneration();
    }
    DeclarePasses(swapchain, proxy, m_capture->BeginFrame());
    m_compiler->Compile(*m_graph, rendercore::RdgCompileOptions::FromCVars(), m_compiled);

    m_commands->open();
    const bool isDrawn = m_executor->Execute(*m_graph, m_compiled, *m_commands);
    if (!isDrawn)
    {
        // Leaves the back buffer in a state that can be presented.
        m_commands->clearTextureFloat(swapchain.GetBackBuffer(), nvrhi::AllSubresources, nvrhi::Color(0.0f));
    }
    m_commands->close();
    m_device.GetNvrhi().executeCommandList(m_commands);
    m_capture->MarkSubmitted();

    // Once: a resize recreates the swapchain at every step.
    if (isFirstGraph && isDrawn)
    {
        const rendercore::TransientMemoryStats& memory = m_transients->GetStats();
        REALITY_LOG(LogSandbox, Info,
                    "Render graph of {}x{}: {} passes in {} groups, {} KiB of transient memory",
                    swapchain.GetExtent().width, swapchain.GetExtent().height, m_compiled.passes.size(),
                    m_compiled.groups.size(), memory.usedBytes / kKibibyte);
    }
    return isDrawn;
}

} // namespace reality::sandbox
