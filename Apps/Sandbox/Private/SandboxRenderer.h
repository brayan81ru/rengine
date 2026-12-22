#pragma once

#include "SandboxState.h"

#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRenderCore/RDG/RdgCompiledGraph.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <filesystem>
#include <memory>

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
class RdgExecutor;
class RenderGraph;
class TransientResourcePool;
} // namespace reality::rendercore

namespace reality::sandbox
{

class QuadRenderer;
class SandboxShaders;
class TextureGallery;

// Draws a frame of the demo with a render graph of two passes: the scene (the background color, the selected
// texture and the row of all of them) into a transient texture, and its copy to the back buffer.
//
// CVar sys.Sandbox.Thumbnail.Border: white frame of the selected thumbnail, as a fraction of it.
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

    // Records and executes. Between a successful BeginFrame of the swapchain and its Present. false, with the
    // reason logged, if the frame could not be drawn; the back buffer is then only cleared.
    bool Draw(const rhi::Swapchain& swapchain, rhi::Extent2D windowSize, const SandboxState& state);

    // Before the swapchain is destroyed.
    void ReleaseSwapchainResources();

private:
    explicit SandboxRenderer(rhi::Device& device) noexcept;

    void DeclarePasses(const rhi::Swapchain& swapchain, rhi::Extent2D windowSize, const SandboxState& state);
    void DrawScene(nvrhi::ICommandList& commands, nvrhi::IFramebuffer& framebuffer, rhi::Extent2D windowSize,
                   const SandboxState& state);

    rhi::Device& m_device;
    // Declaration order matters: they are destroyed in reverse order.
    std::unique_ptr<rhi::SamplerCache> m_samplers;
    std::unique_ptr<rhi::BindlessTables> m_tables;
    std::unique_ptr<TextureGallery> m_gallery;
    std::unique_ptr<SandboxShaders> m_shaders;
    std::unique_ptr<QuadRenderer> m_quads;
    std::unique_ptr<rendercore::TransientResourcePool> m_transients;
    std::unique_ptr<rendercore::RenderGraph> m_graph;
    std::unique_ptr<rendercore::RdgCompiler> m_compiler;
    std::unique_ptr<rendercore::RdgExecutor> m_executor;
    rendercore::RdgCompiledGraph m_compiled;
    nvrhi::CommandListHandle m_commands;
    std::uint64_t m_generation = 0; // Of the swapchain that the executor has framebuffers of.
};

} // namespace reality::sandbox
