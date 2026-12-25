#pragma once

#include <RealityCore/Material/GeneratedMaterialShader.h>
#include <RealityRHI/Platform/Extent2D.h>
#include <RealityEngine/Application/FrameCaptureSource.h>
#include <RealityRenderCore/RDG/RdgCompiledGraph.h>
#include <RealityRenderCore/RDG/RdgGroupTiming.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>
#include <RealityRenderer/ImGui/ImGuiImage.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <vector>

namespace reality::core
{
class MaterialShaderRegistry;
class ThreadPool;
struct MaterialProgramRef;
}

namespace reality::rendercore
{
class RdgCompiler;
class RdgExecutor;
class RdgGpuTimer;
class RenderGraph;
class TransientResourcePool;
class PipelineLibrary;
}

namespace reality::renderer
{
class ImGuiRenderer;
class SceneRenderer;
class StartupScreen;
struct SceneRendererStats;
struct StartupScreenStyle;
}

namespace reality::rhi
{
class BindlessTables;
class Device;
class FramesInFlight;
class SamplerCache;
}

namespace reality::engine
{

class ApplicationShaders;
class IFrameCapture;
class OffscreenImageExchange;
class OffscreenView;
struct FrameProxy;

// Draws a FrameProxy with a render graph. The game and the editor use this one and nothing else, which is what makes the
// viewport show the game as it will be: the same passes draw the scene in both, and only the texture that they write differs.
//
//   1. The scene, with m_sceneExtent, in the format of the window: SceneRenderer::AddPasses and AddUiPass, or a clear if it
//      has no camera. Without FrameProxy::m_sceneImage it goes straight into the window, or into a texture that is copied to
//      it if the size is another one or somebody captures it. With FrameProxy::m_texturePreview, that texture instead.
//   2. With m_sceneImage, a clear of the window. The image is then an opaque ImGuiImage of that id.
//   3. ImGuiRenderer::AddPass over the window, with the images of ImGuiProxy::assets.
//   4. The copies of the IFrameCaptures.
//
// Before all that, in a graph of its own, FrameProxy::m_offscreen: see OffscreenView.
//
// What only the editor shows (gizmos, icons, statistics) is in FrameProxy::m_imgui, so it is never in the image of the scene.
// The outline of the selection is the exception: SceneRenderer draws it, for MeshProxy::isSelected.
//
// It starts in two steps, so that the window can show the progress and go on answering while workers compile:
//
//   auto renderer = FrameRenderer::Create(...);                  // It only asks for the pipelines.
//   renderer->Prewarm(programsOfTheGame);
//   while (...) { renderer->GetPipelines().Update(); renderer->DrawStartup(target, generation, fraction); }
//   if (!renderer->FinishCreation()) { ... }                     // Then BeginFrame, ApplyResources and Draw.
//
// Lifetime: the Device, the ThreadPool and the OffscreenImageExchange must outlive it.
// Threads: the thread that submits to the Device, which is the Render Thread while there is one. AddCapture before that.
class FrameRenderer
{
public:
    // nullptr, with the reason logged, if something could not be created. It does not wait for the pipelines, except the
    // one of the startup screen.
    // colorFormat: of the targets of Draw. hasImGui: false in a program without Dear ImGui, which then needs none of its
    // shaders; FrameProxy::m_imgui must stay empty and m_sceneImage, Invalid. offscreenImages: receives the images of
    // FrameProxy::m_offscreen. knownPipelines: the keys of the pipeline
    // cache, see rendercore::PipelineLibrary::SetKnownKeys.
    static std::unique_ptr<FrameRenderer> Create(rhi::Device& device, nvrhi::Format colorFormat,
                                                 const std::filesystem::path& shaderDirectory, core::ThreadPool& workers,
                                                 bool hasImGui, OffscreenImageExchange& offscreenImages,
                                                 std::span<const std::uint64_t> knownPipelines = {});
    ~FrameRenderer();

    FrameRenderer(const FrameRenderer&) = delete;
    FrameRenderer& operator=(const FrameRenderer&) = delete;

    // See renderer::SceneRenderer::Prewarm and GetUnforeseenPrograms. From the thread of the frames.
    void Prewarm(std::span<const core::MaterialProgramRef> programs,
                 std::span<const core::GeneratedMaterialShader> generated = {});
    const core::MaterialShaderRegistry& GetMaterialShaders() const noexcept { return *m_materialShaders; } // Frozen.
    std::span<const core::MaterialProgramRef> GetUnforeseenPrograms() const noexcept;

    // Records and executes a frame of the startup screen into target, as Draw. Before FinishCreation.
    void DrawStartup(nvrhi::ITexture& target, std::uint64_t generation, float fraction);

    // Draws the frame into a texture that is never presented, of the size of proxy.m_framebufferSize, so that what is
    // created with the first frames of a scene is created while the startup screen is shown. No capture takes part.
    // After FinishCreation and ApplyResources. false as Draw.
    bool DrawWarmup(const FrameProxy& proxy, nvrhi::Format format);

    // The startup screen and the target of DrawWarmup are not needed any more. With the GPU idle or not.
    void ReleaseStartup();

    // Waits for what PipelineStartup waits for, if the caller has not, and checks the passes. Once, before the first Draw.
    // false, with the reason logged: the renderer cannot draw.
    bool FinishCreation();

    void AddCapture(IFrameCapture& capture) { m_captures.push_back(&capture); }

    rendercore::PipelineLibrary& GetPipelines() noexcept;

    // After every successful FramesInFlight::Begin.
    void BeginFrame(const rhi::FramesInFlight& frames);

    // Exactly once per frame, after BeginFrame, whether it is drawn or not: assets of the scene and textures of Dear ImGui.
    // false, with the reason logged, only if the copies could not be submitted.
    bool ApplyResources(const FrameProxy& proxy);

    // Records and executes. target: the back buffer, between a successful BeginFrame of the swapchain and its Present, or any
    // other render target of colorFormat, as in the tests. generation: Swapchain::GetGeneration, never 0; another one releases
    // the framebuffers of the previous targets.
    //
    // false, with the reason logged, if the frame could not be drawn; target is then only cleared.
    bool Draw(nvrhi::ITexture& target, std::uint64_t generation, const FrameProxy& proxy);

    // Of the last Draw.
    const renderer::SceneRendererStats& GetSceneStats() const noexcept;
    std::span<const rendercore::RdgGroupTiming> GetGpuTimings() const noexcept; // See rendercore::RdgGpuTimer.
    std::uint64_t GetGraphNumber() const noexcept;
    std::uint64_t GetTimedGraphNumber() const noexcept;

    const OffscreenView& GetOffscreenView() const noexcept { return *m_offscreen; } // For the tests.

    void FinishCaptures(); // With the GPU idle, before closing.
    void ReleaseFramebuffers(); // Before the swapchain is destroyed.

private:
    explicit FrameRenderer(rhi::Device& device) noexcept;

    bool Execute(nvrhi::ITexture& target); // m_graph.
    void DeclarePasses(nvrhi::ITexture& target, const FrameProxy& proxy);
    void DeclareScene(rendercore::RdgTextureId output, const FrameProxy& proxy);

    rhi::Device& m_device;
    std::vector<IFrameCapture*> m_captures;
    std::vector<FrameCaptureSource> m_sources; // Of the frame, one for each capture. Kept to reuse its memory.
    // Declaration order matters: they are destroyed in reverse order.
    std::unique_ptr<rhi::SamplerCache> m_samplers;
    std::unique_ptr<rhi::BindlessTables> m_tables;
    std::unique_ptr<ApplicationShaders> m_shaders;
    std::unique_ptr<core::MaterialShaderRegistry> m_materialShaders;
    std::unique_ptr<renderer::SceneRenderer> m_scene;
    std::unique_ptr<renderer::ImGuiRenderer> m_imgui; // Null without Dear ImGui.
    std::unique_ptr<rendercore::TransientResourcePool> m_transients;
    std::unique_ptr<renderer::StartupScreen> m_startup; // Null once released, or without its shader.
    std::unique_ptr<renderer::StartupScreenStyle> m_startupStyle;
    std::unique_ptr<rendercore::RenderGraph> m_graph;
    std::unique_ptr<rendercore::RdgCompiler> m_compiler;
    std::unique_ptr<rendercore::RdgGpuTimer> m_timer; // The executor uses it.
    std::unique_ptr<rendercore::RdgExecutor> m_executor;
    std::unique_ptr<OffscreenView> m_offscreen; // Never null.
    rendercore::RdgCompiledGraph m_compiled;
    std::vector<renderer::ImGuiImage> m_images; // Of the frame. Kept to reuse its memory.
    nvrhi::CommandListHandle m_commands;
    nvrhi::TextureHandle m_warmup; // Of DrawWarmup.
    bool m_isWarmingUp = false;
    std::uint64_t m_generation = 0; // Of the targets that the executor has framebuffers of.
};

} // namespace reality::engine
