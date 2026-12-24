#include "SandboxRenderer.h"

#include "FrameCapture.h"
#include "SandboxLog.h"
#include "SandboxProxy.h"
#include "SandboxShaders.h"

#include <RealityCore/Log/Log.h>
#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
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

#include <algorithm>

namespace reality::sandbox
{

namespace
{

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
    renderer->m_shaders = std::make_unique<SandboxShaders>(device, shaderDirectory, workers);
    renderer->m_materialShaders = std::make_unique<core::MaterialShaderRegistry>();
    core::CoreMaterialShaders::Register(*renderer->m_materialShaders);
    renderer->m_materialShaders->Freeze();
    renderer->m_scene = renderer::SceneRenderer::Create(device, renderer->m_shaders->GetPipelines(),
                                                        *renderer->m_tables, *renderer->m_samplers,
                                                        *renderer->m_materialShaders, colorFormat);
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
    if (!renderer->m_scene || !renderer->m_imgui
        || !renderer->m_commands)
    {
        return nullptr;
    }
    return renderer;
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

std::uint64_t SandboxRenderer::GetGraphNumber() const noexcept
{
    return m_timer->GetGraphNumber();
}

std::uint64_t SandboxRenderer::GetTimedGraphNumber() const noexcept
{
    return m_timer->GetTimedGraphNumber();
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
    const rhi::Extent2D windowExtent = swapchain.GetExtent();
    const rhi::Extent2D extent = proxy.renderSize;
    // The format of the back buffer, so that the pipelines and a plain copy work.
    const rendercore::RdgTextureDesc screenDesc{
        .width = extent.width, .height = extent.height, .format = swapchain.GetFormat()};

    m_graph->Reset();
    const rendercore::RdgTextureId backBuffer =
        m_graph->ImportTexture("BackBuffer", *swapchain.GetBackBuffer());
    // The scene draws straight into the back buffer, unless the frame has to be read back or has another size.
    const rendercore::RdgTextureId target = isCaptured || extent != windowExtent ? m_graph->CreateTexture("Screen", screenDesc) : backBuffer;
    DeclareScene(proxy, target);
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
            .Execute([target, backBuffer, extent, windowExtent](const rendercore::RdgPassContext& context) {
                nvrhi::ICommandList& commands = context.GetCommandList();
                if (extent.width < windowExtent.width || extent.height < windowExtent.height)
                {
                    commands.clearTextureFloat(&context.GetTexture(backBuffer), nvrhi::AllSubresources, nvrhi::Color(0.0f));
                }
                const nvrhi::TextureSlice slice = nvrhi::TextureSlice().setSize(
                    std::min(extent.width, windowExtent.width), std::min(extent.height, windowExtent.height));
                commands.copyTexture(&context.GetTexture(backBuffer), slice, &context.GetTexture(target), slice);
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
                    proxy.renderSize.width, proxy.renderSize.height, m_compiled.passes.size(),
                    m_compiled.groups.size(), memory.usedBytes / kKibibyte);
    }
    return isDrawn;
}

} // namespace reality::sandbox
