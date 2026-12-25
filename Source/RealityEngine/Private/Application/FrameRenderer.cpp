#include <RealityEngine/Application/FrameRenderer.h>

#include "Scene/SceneLog.h"

#include <RealityCore/Log/Log.h>
#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityEngine/Application/ApplicationShaders.h>
#include <RealityEngine/Application/FrameProxy.h>
#include <RealityEngine/Application/IFrameCapture.h>
#include <RealityEngine/Application/OffscreenView.h>
#include <RealityEngine/Application/PipelineStartup.h>
#include <RealityEngine/Application/StartupPhase.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderCore/RDG/RdgCompileOptions.h>
#include <RealityRenderCore/RDG/RdgCompiler.h>
#include <RealityRenderCore/RDG/RdgExecutor.h>
#include <RealityRenderCore/RDG/RdgGpuTimer.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Transient/TransientResourcePool.h>
#include <RealityRenderer/ImGui/ImGuiRenderer.h>
#include <RealityRenderer/Renderer/SceneRenderer.h>
#include <RealityRenderer/Startup/StartupScreen.h>
#include <RealityRenderer/Startup/StartupScreenProxy.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <thread>

namespace reality::engine
{
namespace
{

void AddClear(rendercore::RenderGraph& graph, const char* name, rendercore::RdgTextureId target)
{
    graph.AddPass(name, rendercore::RdgPassKind::Raster)
        .Color({.texture = target, .load = rendercore::RdgLoad::Clear, .clearColor = nvrhi::Color(0.0f, 0.0f, 0.0f, 1.0f)})
        .Execute([](const rendercore::RdgPassContext&) {});
}

// The part of source that fits in target, from the top left corner; the rest of target is black.
void AddCopy(rendercore::RenderGraph& graph, rendercore::RdgTextureId source, rendercore::RdgTextureId target,
             rhi::Extent2D sourceExtent, rhi::Extent2D targetExtent)
{
    // A pass of its own, so that there is a barrier between the two writes.
    const bool isPartial = sourceExtent.width < targetExtent.width || sourceExtent.height < targetExtent.height;
    if (isPartial)
    {
        AddClear(graph, "Composite.Clear", target);
    }
    graph.AddPass("Composite", rendercore::RdgPassKind::Copy)
        .Read(source, rendercore::RdgAccess::CopyRead)
        .Write(target, rendercore::RdgAccess::CopyWrite,
               isPartial ? rendercore::RdgLoad::Keep : rendercore::RdgLoad::Discard)
        .Execute([source, target, sourceExtent, targetExtent](const rendercore::RdgPassContext& context) {
            nvrhi::ICommandList& commands = context.GetCommandList();
            const nvrhi::TextureSlice slice =
                nvrhi::TextureSlice().setSize(std::min(sourceExtent.width, targetExtent.width),
                                              std::min(sourceExtent.height, targetExtent.height));
            commands.copyTexture(&context.GetTexture(target), slice, &context.GetTexture(source), slice);
        });
}

} // namespace

FrameRenderer::FrameRenderer(rhi::Device& device) noexcept
    : m_device(device)
{
}

FrameRenderer::~FrameRenderer() = default;

std::unique_ptr<FrameRenderer> FrameRenderer::Create(rhi::Device& device, nvrhi::Format colorFormat,
                                                     const std::filesystem::path& shaderDirectory,
                                                     core::ThreadPool& workers, bool hasImGui,
                                                     OffscreenImageExchange& offscreenImages,
                                                     std::span<const std::uint64_t> knownPipelines)
{
    std::unique_ptr<FrameRenderer> renderer(new FrameRenderer(device));
    renderer->m_samplers = std::make_unique<rhi::SamplerCache>(device);
    renderer->m_tables = rhi::BindlessTables::Create(device);
    if (!renderer->m_tables)
    {
        return nullptr;
    }
    renderer->m_shaders = std::make_unique<ApplicationShaders>(device, shaderDirectory, workers);
    // Before anything asks for a pipeline.
    renderer->m_shaders->GetPipelines().SetKnownKeys(knownPipelines);
    // First, so that it is the first pipeline that exists. Without it the start goes on with an empty window.
    renderer->m_startup =
        renderer::StartupScreen::Create(device, renderer->m_shaders->GetPipelines(), colorFormat);
    renderer->m_startupStyle =
        std::make_unique<renderer::StartupScreenStyle>(renderer::StartupScreenStyle::FromCVars());
    renderer->m_materialShaders = std::make_unique<core::MaterialShaderRegistry>();
    core::CoreMaterialShaders::Register(*renderer->m_materialShaders);
    renderer->m_materialShaders->Freeze();
    renderer->m_scene = renderer::SceneRenderer::Create(device, renderer->m_shaders->GetPipelines(),
                                                        *renderer->m_tables, *renderer->m_samplers,
                                                        *renderer->m_materialShaders,
                                                        renderer->m_shaders->GetGenerated(), colorFormat, hasImGui);
    if (hasImGui)
    {
        renderer->m_imgui = renderer::ImGuiRenderer::Create(device, renderer->m_shaders->GetPipelines(),
                                                            *renderer->m_tables, *renderer->m_samplers, colorFormat);
        if (!renderer->m_imgui)
        {
            return nullptr;
        }
    }
    renderer->m_transients = std::make_unique<rendercore::TransientResourcePool>(device);
    renderer->m_graph = std::make_unique<rendercore::RenderGraph>();
    renderer->m_compiler = std::make_unique<rendercore::RdgCompiler>();
    renderer->m_timer = std::make_unique<rendercore::RdgGpuTimer>(device);
    renderer->m_executor = std::make_unique<rendercore::RdgExecutor>(device, *renderer->m_transients,
                                                                     renderer->m_timer.get());
    renderer->m_commands = device.GetNvrhi().createCommandList();
    if (!renderer->m_scene || !renderer->m_commands)
    {
        return nullptr;
    }
    renderer->m_offscreen = std::make_unique<OffscreenView>(device, renderer->m_shaders->GetPipelines(),
                                                            *renderer->m_scene, colorFormat, offscreenImages);
    return renderer;
}

void FrameRenderer::Prewarm(std::span<const core::MaterialProgramRef> programs,
                            std::span<const core::GeneratedMaterialShader> generated)
{
    m_scene->Prewarm(programs, generated);
}

std::span<const core::MaterialProgramRef> FrameRenderer::GetUnforeseenPrograms() const noexcept
{
    return m_scene->GetUnforeseenPrograms();
}

void FrameRenderer::DrawStartup(nvrhi::ITexture& target, std::uint64_t generation, float fraction)
{
    if (m_generation != generation)
    {
        m_executor->ReleaseFramebuffers();
        m_generation = generation;
    }
    m_graph->Reset();
    const rendercore::RdgTextureId output = m_graph->ImportTexture("Target", target);
    if (m_startup)
    {
        m_startup->AddPass(*m_graph, {.progress = fraction, .style = *m_startupStyle}, output);
    }
    else
    {
        AddClear(*m_graph, "Startup", output);
    }
    static_cast<void>(Execute(target));
}

bool FrameRenderer::FinishCreation()
{
    rendercore::PipelineLibrary& pipelines = m_shaders->GetPipelines();
    PipelineStartup startup(PipelineStartup::IsPrecompileMode());
    pipelines.Update();
    while (startup.Update(pipelines.GetProgress(), 0.0) != StartupPhase::Done)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        pipelines.Update();
    }
    return m_scene->FinishCreation();
}

bool FrameRenderer::DrawWarmup(const FrameProxy& proxy, nvrhi::Format format)
{
    const rhi::Extent2D extent = proxy.m_framebufferSize;
    if (extent.IsEmpty())
    {
        return true;
    }
    if (!m_warmup || m_warmup->getDesc().width != extent.width || m_warmup->getDesc().height != extent.height)
    {
        nvrhi::TextureDesc desc;
        desc.width = extent.width;
        desc.height = extent.height;
        desc.format = format;
        desc.isRenderTarget = true;
        desc.debugName = "Warmup";
        desc.enableAutomaticStateTracking(nvrhi::ResourceStates::RenderTarget);
        m_executor->ReleaseFramebuffers();
        m_warmup = m_device.GetNvrhi().createTexture(desc);
        if (!m_warmup)
        {
            return false;
        }
    }
    m_isWarmingUp = true;
    DeclarePasses(*m_warmup, proxy);
    m_isWarmingUp = false;
    return Execute(*m_warmup);
}

void FrameRenderer::ReleaseStartup()
{
    m_startup.reset();
    if (m_warmup)
    {
        m_executor->ReleaseFramebuffers();
        m_warmup = nullptr;
    }
}

rendercore::PipelineLibrary& FrameRenderer::GetPipelines() noexcept
{
    return m_shaders->GetPipelines();
}

void FrameRenderer::BeginFrame(const rhi::FramesInFlight& frames)
{
    m_tables->BeginFrame(frames);
    m_shaders->Update();
    m_offscreen->BeginFrame(frames);
    for (IFrameCapture* const capture : m_captures)
    {
        capture->Poll();
    }
}

bool FrameRenderer::ApplyResources(const FrameProxy& proxy)
{
    return m_scene->ApplyAssets(proxy.m_scene.assets) && (!m_imgui || m_imgui->ApplyTextures(proxy.m_imgui));
}

const renderer::SceneRendererStats& FrameRenderer::GetSceneStats() const noexcept
{
    return m_scene->GetStats();
}

std::span<const rendercore::RdgGroupTiming> FrameRenderer::GetGpuTimings() const noexcept
{
    return m_timer->GetTimings();
}

std::uint64_t FrameRenderer::GetGraphNumber() const noexcept
{
    return m_timer->GetGraphNumber();
}

std::uint64_t FrameRenderer::GetTimedGraphNumber() const noexcept
{
    return m_timer->GetTimedGraphNumber();
}

void FrameRenderer::FinishCaptures()
{
    for (IFrameCapture* const capture : m_captures)
    {
        capture->Poll();
    }
}

void FrameRenderer::ReleaseFramebuffers()
{
    m_executor->ReleaseFramebuffers();
    m_generation = 0;
}

void FrameRenderer::DeclareScene(rendercore::RdgTextureId output, const FrameProxy& proxy)
{
    if (proxy.m_texturePreview)
    {
        m_scene->AddTexturePreviewPass(*m_graph, *proxy.m_texturePreview, output);
        return;
    }
    if (!m_scene->AddPasses(*m_graph, proxy.m_scene, output))
    {
        // Without a camera there is nothing to draw, but the image must be written.
        AddClear(*m_graph, "NoCamera", output);
    }
    m_scene->AddUiPass(*m_graph, proxy.m_scene.ui, output);
}

void FrameRenderer::DeclarePasses(nvrhi::ITexture& target, const FrameProxy& proxy)
{
    const nvrhi::TextureDesc& desc = target.getDesc();
    const rhi::Extent2D windowExtent{desc.width, desc.height};
    const rhi::Extent2D sceneExtent = proxy.m_sceneExtent;
    const bool hasScene = !sceneExtent.IsEmpty();
    const bool isWindowScene = proxy.m_sceneImage == renderer::ImGuiTextureId::Invalid;

    bool isSceneCaptured = false;
    bool isWindowCaptured = false;
    m_sources.clear();
    for (IFrameCapture* const capture : m_captures)
    {
        FrameCaptureSource source = m_isWarmingUp ? FrameCaptureSource::None : capture->SelectSource(proxy);
        if (source == FrameCaptureSource::Scene && !hasScene)
        {
            source = FrameCaptureSource::None;
        }
        isSceneCaptured |= source == FrameCaptureSource::Scene;
        isWindowCaptured |= source == FrameCaptureSource::Window;
        m_sources.push_back(source);
    }

    m_graph->Reset();
    m_images.clear();
    const rendercore::RdgTextureId output = m_graph->ImportTexture("Target", target);
    const rendercore::RdgTextureId window = isWindowCaptured
        ? m_graph->CreateTexture(
              "Window", {.width = windowExtent.width, .height = windowExtent.height, .format = desc.format})
        : output;
    rendercore::RdgTextureId scene = window;
    const bool isDirect = isWindowScene && !isSceneCaptured && sceneExtent == windowExtent;
    if (hasScene)
    {
        if (!isDirect)
        {
            scene = m_graph->CreateTexture(
                "Scene", {.width = sceneExtent.width, .height = sceneExtent.height, .format = desc.format});
        }
        DeclareScene(scene, proxy);
    }
    if (isWindowScene && hasScene)
    {
        if (!isDirect)
        {
            AddCopy(*m_graph, scene, window, sceneExtent, windowExtent);
        }
    }
    else
    {
        AddClear(*m_graph, "Background", window);
        if (hasScene)
        {
            m_images.push_back({.id = proxy.m_sceneImage, .texture = scene, .isOpaque = true});
        }
    }
    if (m_imgui)
    {
        for (const renderer::ImGuiAssetImage& image : proxy.m_imgui.assets)
        {
            m_images.push_back({.id = image.id, .asset = m_scene->FindTexture(image.asset)});
        }
        m_imgui->AddPass(*m_graph, proxy.m_imgui, window, m_images);
    }
    for (std::size_t i = 0; i < m_captures.size(); ++i)
    {
        if (m_sources[i] != FrameCaptureSource::None)
        {
            m_captures[i]->AddPass(*m_graph, m_sources[i] == FrameCaptureSource::Scene ? scene : window);
        }
    }
    if (window != output)
    {
        AddCopy(*m_graph, window, output, windowExtent, windowExtent);
    }
}

bool FrameRenderer::Draw(nvrhi::ITexture& target, std::uint64_t generation, const FrameProxy& proxy)
{
    if (m_generation != generation)
    {
        m_executor->ReleaseFramebuffers();
        m_generation = generation;
    }
    m_offscreen->Draw(proxy.m_offscreen);
    DeclarePasses(target, proxy);
    const bool isDrawn = Execute(target);
    for (IFrameCapture* const capture : m_captures)
    {
        capture->MarkSubmitted();
    }
    return isDrawn;
}

bool FrameRenderer::Execute(nvrhi::ITexture& target)
{
    m_compiler->Compile(*m_graph, rendercore::RdgCompileOptions::FromCVars(), m_compiled);

    m_commands->open();
    const bool isDrawn = m_executor->Execute(*m_graph, m_compiled, *m_commands);
    if (!isDrawn)
    {
        // Leaves the target in a state that can be presented.
        m_commands->clearTextureFloat(&target, nvrhi::AllSubresources, nvrhi::Color(0.0f));
    }
    m_commands->close();
    m_device.GetNvrhi().executeCommandList(m_commands);
    return isDrawn;
}

} // namespace reality::engine
