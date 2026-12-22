#pragma once

#include "SandboxState.h"

#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRenderCore/RDG/RdgCompiledGraph.h>
#include <RealityRenderCore/RDG/RdgGroupTiming.h>
#include <RealityRenderCore/RDG/RdgGroupTiming.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>
#include <RealityRenderer/Renderer/SceneRendererStats.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <span>

namespace reality::core
{
class ThreadPool;
}

namespace reality::rhi
{
class BindlessTables;
class Device;
class FramesInFlight;
class SamplerCache;
class Swapchain;
} // namespace reality::rhi

namespace reality::rendercore
{
class RdgCompiler;
class RdgGpuTimer;
class RdgGpuTimer;
class RdgExecutor;
class RenderGraph;
class TransientResourcePool;
} // namespace reality::rendercore

namespace reality::renderer
{
class ImGuiRenderer;
class ImGuiRenderer;
class SceneRenderer;
struct ImGuiProxy;
struct ImGuiProxy;
struct SceneAssetUpdates;
} // namespace reality::renderer

namespace reality::sandbox
{

class FrameCapture;
class QuadRenderer;
class SandboxShaders;
class TextureGallery;
struct SandboxProxy;

// Draws a frame of the demo with a render graph. In the 3D view, renderer::SceneRenderer declares its passes over
// the back buffer. In the 2D view there are two: the background color, the selected texture and the row of all of
// them into a transient texture, and its copy to the back buffer. The 2D of SceneProxy::ui goes on top, then the
// capture of the frame, and last Dear ImGui.
//
// CVar sys.Sandbox.Thumbnail.Border: white frame of the selected thumbnail, as a fraction of it. Those of
// FrameCapture save a frame to a file.
//
// Lifetime: the Device and the ThreadPool must outlive it.
// Threads: the thread that submits to the Device, which is the Render Thread while there is one.
// GetTextureCount and GetTextureIndex are fixed by Create and safe from any thread.
class SandboxRenderer
{
public:
    // nullptr, with the reason logged, if something could not be created.
    static std::unique_ptr<SandboxRenderer> Create(rhi::Device& device, nvrhi::Format colorFormat,
                                                   const std::filesystem::path& shaderDirectory,
                                                   core::ThreadPool& workers);
    ~SandboxRenderer();

    SandboxRenderer(const SandboxRenderer&) = delete;
    SandboxRenderer& operator=(const SandboxRenderer&) = delete;

    std::uint32_t GetTextureCount() const noexcept;
    // Bindless index of a texture of the gallery.
    std::uint32_t GetTextureIndex(std::uint32_t number) const;

    // After every successful FramesInFlight::Begin.
    void BeginFrame(const rhi::FramesInFlight& frames);

    // Exactly once per frame, after BeginFrame, whether it is drawn or not. See SceneRenderer::ApplyAssets.
    bool ApplyAssets(const renderer::SceneAssetUpdates& updates);

    // Like ApplyAssets, for Dear ImGui. See ImGuiRenderer::ApplyTextures.
    bool ApplyTextures(const renderer::ImGuiProxy& proxy);

    // Of the GPU, see rendercore::RdgGpuTimer. Empty while r.RDG.GpuTimings is off. Valid until the next Draw.
    std::span<const rendercore::RdgGroupTiming> GetGpuTimings() const noexcept;

    // Records and executes. Between a successful BeginFrame of the swapchain and its Present. false, with the
    // reason logged, if the frame could not be drawn; the back buffer is then only cleared.
    bool Draw(const rhi::Swapchain& swapchain, const SandboxProxy& proxy);

    // Of the last 3D frame.
    const renderer::SceneRendererStats& GetSceneStats() const noexcept;

    // Writes the capture if one is pending. Call it with the GPU idle before closing.
    void FinishCapture();

    // Before the swapchain is destroyed.
    void ReleaseSwapchainResources();

private:
    explicit SandboxRenderer(rhi::Device& device) noexcept;

    void DeclarePasses(const rhi::Swapchain& swapchain, const SandboxProxy& proxy, bool isCaptured);
    void DeclareScene(const SandboxProxy& proxy, rendercore::RdgTextureId target);
    void Declare2D(rhi::Extent2D windowSize, const SandboxState& state, rendercore::RdgTextureId target);
    void Draw2D(nvrhi::ICommandList& commands, nvrhi::IFramebuffer& framebuffer, rhi::Extent2D windowSize,
                   const SandboxState& state);

    rhi::Device& m_device;
    // Declaration order matters: they are destroyed in reverse order.
    std::unique_ptr<rhi::SamplerCache> m_samplers;
    std::unique_ptr<rhi::BindlessTables> m_tables;
    std::unique_ptr<TextureGallery> m_gallery;
    std::unique_ptr<SandboxShaders> m_shaders;
    std::unique_ptr<QuadRenderer> m_quads;
    std::unique_ptr<renderer::SceneRenderer> m_scene;
    std::unique_ptr<renderer::ImGuiRenderer> m_imgui;
    std::unique_ptr<FrameCapture> m_capture;
    std::unique_ptr<rendercore::TransientResourcePool> m_transients;
    std::unique_ptr<rendercore::RenderGraph> m_graph;
    std::unique_ptr<rendercore::RdgCompiler> m_compiler;
    std::unique_ptr<rendercore::RdgGpuTimer> m_timer; // The executor uses it.
    std::unique_ptr<rendercore::RdgExecutor> m_executor;
    rendercore::RdgCompiledGraph m_compiled;
    nvrhi::CommandListHandle m_commands;
    std::uint64_t m_generation = 0; // Of the swapchain that the executor has framebuffers of.
};

} // namespace reality::sandbox
