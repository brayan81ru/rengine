#pragma once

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
struct SceneRendererStats;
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
struct FrameProxy;

// Draws a FrameProxy with a render graph. The game and the editor use this one and nothing else, which is what makes the
// viewport show the game as it will be: the same passes draw the scene in both, and only the texture that they write differs.
//
//   1. The scene, with m_sceneExtent, in the format of the window: SceneRenderer::AddPasses and AddUiPass, or a clear if it
//      has no camera. Without FrameProxy::m_sceneImage it goes straight into the window, or into a texture that is copied to
//      it if the size is another one or somebody captures it.
//   2. With m_sceneImage, a clear of the window. The image is then an opaque ImGuiImage of that id.
//   3. ImGuiRenderer::AddPass over the window, with the images of ImGuiProxy::assets.
//   4. The copies of the IFrameCaptures.
//
// What only the editor shows (gizmos, icons, statistics) is in FrameProxy::m_imgui, so it is never in the image of the scene.
// The outline of the selection is the exception: SceneRenderer draws it, for MeshProxy::isSelected.
//
// Lifetime: the Device and the ThreadPool must outlive it.
// Threads: the thread that submits to the Device, which is the Render Thread while there is one. AddCapture before that.
class FrameRenderer
{
public:
    // nullptr, with the reason logged, if something could not be created. It blocks until the pipelines that
    // the first frame needs are ready and, with rendercore::PipelineCreationMode::Precompile, all those requested.
    // colorFormat: of the targets of Draw. hasImGui: false in a program without Dear ImGui, which then needs none of its
    // shaders; FrameProxy::m_imgui must stay empty and m_sceneImage, Invalid. knownPipelines: the keys of the pipeline
    // cache, see rendercore::PipelineLibrary::SetKnownKeys.
    static std::unique_ptr<FrameRenderer> Create(rhi::Device& device, nvrhi::Format colorFormat,
                                                 const std::filesystem::path& shaderDirectory, core::ThreadPool& workers,
                                                 bool hasImGui,
                                                 std::span<const std::uint64_t> knownPipelines = {});
    ~FrameRenderer();

    FrameRenderer(const FrameRenderer&) = delete;
    FrameRenderer& operator=(const FrameRenderer&) = delete;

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

    void FinishCaptures(); // With the GPU idle, before closing.
    void ReleaseFramebuffers(); // Before the swapchain is destroyed.

private:
    explicit FrameRenderer(rhi::Device& device) noexcept;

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
    std::unique_ptr<rendercore::RenderGraph> m_graph;
    std::unique_ptr<rendercore::RdgCompiler> m_compiler;
    std::unique_ptr<rendercore::RdgGpuTimer> m_timer; // The executor uses it.
    std::unique_ptr<rendercore::RdgExecutor> m_executor;
    rendercore::RdgCompiledGraph m_compiled;
    std::vector<renderer::ImGuiImage> m_images; // Of the frame. Kept to reuse its memory.
    nvrhi::CommandListHandle m_commands;
    std::uint64_t m_generation = 0; // Of the targets that the executor has framebuffers of.
};

} // namespace reality::engine
