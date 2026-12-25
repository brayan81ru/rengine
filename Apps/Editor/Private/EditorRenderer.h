#pragma once

#include <RealityRenderCore/RDG/RdgCompiledGraph.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>
#include <RealityRenderer/ImGui/ImGuiImage.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <filesystem>
#include <memory>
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
class RenderGraph;
class TransientResourcePool;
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
class Swapchain;
}

namespace reality::editorapp
{

class EditorShaders;
class WindowScreenshot;
struct EditorProxy;

// Draws a frame of the editor with a render graph:
//
//   1. If viewportExtent is not empty, the texture "Viewport", with that size and the format of the swapchain, which is
//      the one given to SceneRenderer::Create. SceneRenderer::AddPasses and AddUiPass write it, or a clear without camera.
//   2. A clear of the window: ImGuiRenderer keeps what there is under it.
//   3. ImGuiRenderer::AddPass over the window, with "Viewport" as an opaque ImGuiImage of viewportImage, and those of
//      ImGuiProxy::assets.
//   4. With isCaptured, 2 and 3 go to a texture, which WindowScreenshot reads and a copy takes to the back buffer.
//
// Lifetime: the Device, the ThreadPool and the WindowScreenshot must outlive it.
// Threads: the thread that submits to the Device, which is the Render Thread while there is one.
class EditorRenderer
{
public:
    // nullptr, with the reason logged, if something could not be created. It blocks until the pipelines are ready.
    static std::unique_ptr<EditorRenderer> Create(rhi::Device& device, nvrhi::Format colorFormat,
                                                  const std::filesystem::path& shaderDirectory, core::ThreadPool& workers,
                                                  WindowScreenshot& screenshot);
    ~EditorRenderer();

    EditorRenderer(const EditorRenderer&) = delete;
    EditorRenderer& operator=(const EditorRenderer&) = delete;

    // After every successful FramesInFlight::Begin.
    void BeginFrame(const rhi::FramesInFlight& frames);

    // Exactly once per frame, after BeginFrame, whether it is drawn or not: assets of the scene and textures of Dear
    // ImGui. false, with the reason logged, only if the copies could not be submitted.
    bool ApplyResources(const EditorProxy& proxy);

    // Records and executes. Between a successful BeginFrame of the swapchain and its Present. false, with the reason
    // logged, if the frame could not be drawn; the back buffer is then only cleared.
    bool Draw(const rhi::Swapchain& swapchain, const EditorProxy& proxy);

    const renderer::SceneRendererStats& GetSceneStats() const noexcept; // Of the last frame.

    // Before the swapchain is destroyed.
    void ReleaseSwapchainResources();

private:
    EditorRenderer(rhi::Device& device, WindowScreenshot& screenshot) noexcept;

    void DeclarePasses(const rhi::Swapchain& swapchain, const EditorProxy& proxy);
    void DeclareViewport(nvrhi::Format format, const EditorProxy& proxy); // Fills m_images.

    rhi::Device& m_device;
    WindowScreenshot& m_screenshot;
    // Declaration order matters: they are destroyed in reverse order.
    std::unique_ptr<rhi::SamplerCache> m_samplers;
    std::unique_ptr<rhi::BindlessTables> m_tables;
    std::unique_ptr<EditorShaders> m_shaders;
    std::unique_ptr<core::MaterialShaderRegistry> m_materialShaders;
    std::unique_ptr<renderer::SceneRenderer> m_scene;
    std::unique_ptr<renderer::ImGuiRenderer> m_imgui;
    std::unique_ptr<rendercore::TransientResourcePool> m_transients;
    std::unique_ptr<rendercore::RenderGraph> m_graph;
    std::unique_ptr<rendercore::RdgCompiler> m_compiler;
    std::unique_ptr<rendercore::RdgExecutor> m_executor;
    rendercore::RdgCompiledGraph m_compiled;
    std::vector<renderer::ImGuiImage> m_images; // Of the frame. Kept to reuse its memory.
    nvrhi::CommandListHandle m_commands;
    std::uint64_t m_generation = 0; // Of the swapchain that the executor has framebuffers of.
};

} // namespace reality::editorapp
