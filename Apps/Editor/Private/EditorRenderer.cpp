#include "EditorRenderer.h"

#include "EditorProxy.h"
#include "EditorShaders.h"
#include "WindowScreenshot.h"

#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRHI/Swapchain/Swapchain.h>
#include <RealityRenderCore/RDG/RdgCompileOptions.h>
#include <RealityRenderCore/RDG/RdgCompiler.h>
#include <RealityRenderCore/RDG/RdgExecutor.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Transient/TransientResourcePool.h>
#include <RealityRenderer/ImGui/ImGuiRenderer.h>
#include <RealityRenderer/Renderer/SceneRenderer.h>

namespace reality::editorapp
{
namespace
{

// Behind the panels, and in the place of the scene while there is none.
const nvrhi::Color kBackground(0.0f, 0.0f, 0.0f, 1.0f);
const nvrhi::Color kNoScene(0.01f, 0.01f, 0.01f, 1.0f);

void AddClear(rendercore::RenderGraph& graph, const char* name, rendercore::RdgTextureId target,
              const nvrhi::Color& color)
{
    graph.AddPass(name, rendercore::RdgPassKind::Raster)
        .Color({.texture = target, .load = rendercore::RdgLoad::Clear, .clearColor = color})
        .Execute([](const rendercore::RdgPassContext&) {});
}

} // namespace

EditorRenderer::EditorRenderer(rhi::Device& device, WindowScreenshot& screenshot) noexcept
    : m_device(device)
    , m_screenshot(screenshot)
{
}

EditorRenderer::~EditorRenderer() = default;

std::unique_ptr<EditorRenderer> EditorRenderer::Create(rhi::Device& device, nvrhi::Format colorFormat,
                                                       const std::filesystem::path& shaderDirectory,
                                                       core::ThreadPool& workers, WindowScreenshot& screenshot)
{
    std::unique_ptr<EditorRenderer> renderer(new EditorRenderer(device, screenshot));
    renderer->m_samplers = std::make_unique<rhi::SamplerCache>(device);
    renderer->m_tables = rhi::BindlessTables::Create(device);
    if (!renderer->m_tables)
    {
        return nullptr;
    }
    renderer->m_shaders = std::make_unique<EditorShaders>(device, shaderDirectory, workers);
    renderer->m_materialShaders = std::make_unique<core::MaterialShaderRegistry>();
    core::CoreMaterialShaders::Register(*renderer->m_materialShaders);
    renderer->m_materialShaders->Freeze();
    renderer->m_scene = renderer::SceneRenderer::Create(device, renderer->m_shaders->GetPipelines(),
                                                        *renderer->m_tables, *renderer->m_samplers,
                                                        *renderer->m_materialShaders, colorFormat);
    renderer->m_imgui = renderer::ImGuiRenderer::Create(device, renderer->m_shaders->GetPipelines(),
                                                        *renderer->m_tables, *renderer->m_samplers, colorFormat);
    renderer->m_transients = std::make_unique<rendercore::TransientResourcePool>(device);
    renderer->m_graph = std::make_unique<rendercore::RenderGraph>();
    renderer->m_compiler = std::make_unique<rendercore::RdgCompiler>();
    renderer->m_executor = std::make_unique<rendercore::RdgExecutor>(device, *renderer->m_transients);
    renderer->m_commands = device.GetNvrhi().createCommandList();
    if (!renderer->m_scene || !renderer->m_imgui || !renderer->m_commands)
    {
        return nullptr;
    }
    return renderer;
}

void EditorRenderer::BeginFrame(const rhi::FramesInFlight& frames)
{
    m_tables->BeginFrame(frames);
    m_shaders->Update();
    m_screenshot.Poll();
}

bool EditorRenderer::ApplyResources(const EditorProxy& proxy)
{
    return m_scene->ApplyAssets(proxy.scene.assets) && m_imgui->ApplyTextures(proxy.imgui);
}

const renderer::SceneRendererStats& EditorRenderer::GetSceneStats() const noexcept
{
    return m_scene->GetStats();
}

void EditorRenderer::ReleaseSwapchainResources()
{
    m_executor->ReleaseFramebuffers();
    m_generation = 0;
}

void EditorRenderer::DeclareViewport(nvrhi::Format format, const EditorProxy& proxy)
{
    m_images.clear();
    if (!proxy.viewportExtent.IsEmpty())
    {
        const rendercore::RdgTextureId viewport = m_graph->CreateTexture(
            "Viewport",
            {.width = proxy.viewportExtent.width, .height = proxy.viewportExtent.height, .format = format});
        if (!m_scene->AddPasses(*m_graph, proxy.scene, viewport))
        {
            AddClear(*m_graph, "NoScene", viewport, kNoScene);
        }
        m_scene->AddUiPass(*m_graph, proxy.scene.ui, viewport);
        m_images.push_back({.id = proxy.viewportImage, .texture = viewport, .isOpaque = true});
    }
    for (const renderer::ImGuiAssetImage& image : proxy.imgui.assets)
    {
        m_images.push_back({.id = image.id, .asset = m_scene->FindTexture(image.asset)});
    }
}

void EditorRenderer::DeclarePasses(const rhi::Swapchain& swapchain, const EditorProxy& proxy)
{
    const rhi::Extent2D extent = swapchain.GetExtent();
    m_graph->Reset();
    const rendercore::RdgTextureId backBuffer = m_graph->ImportTexture("BackBuffer", *swapchain.GetBackBuffer());
    DeclareViewport(swapchain.GetFormat(), proxy);
    const rendercore::RdgTextureId target = proxy.isCaptured
        ? m_graph->CreateTexture("Window",
                                 {.width = extent.width, .height = extent.height, .format = swapchain.GetFormat()})
        : backBuffer;
    AddClear(*m_graph, "Window", target, kBackground);
    m_imgui->AddPass(*m_graph, proxy.imgui, target, m_images);
    if (target != backBuffer)
    {
        m_screenshot.AddPass(*m_graph, target);
        m_graph->AddPass("Composite", rendercore::RdgPassKind::Copy)
            .Read(target, rendercore::RdgAccess::CopyRead)
            .Write(backBuffer, rendercore::RdgAccess::CopyWrite, rendercore::RdgLoad::Discard)
            .Execute([target, backBuffer](const rendercore::RdgPassContext& context) {
                context.GetCommandList().copyTexture(&context.GetTexture(backBuffer), nvrhi::TextureSlice(),
                                                     &context.GetTexture(target), nvrhi::TextureSlice());
            });
    }
}

bool EditorRenderer::Draw(const rhi::Swapchain& swapchain, const EditorProxy& proxy)
{
    if (m_generation != swapchain.GetGeneration())
    {
        m_executor->ReleaseFramebuffers();
        m_generation = swapchain.GetGeneration();
    }
    DeclarePasses(swapchain, proxy);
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
    m_screenshot.MarkSubmitted();
    return isDrawn;
}

} // namespace reality::editorapp
