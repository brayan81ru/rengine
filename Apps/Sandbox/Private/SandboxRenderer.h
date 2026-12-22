#pragma once

#include "SandboxState.h"

#include <RealityRHI/Platform/Extent2D.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <unordered_map>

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

namespace reality::sandbox
{

class QuadRenderer;
class SandboxShaders;
class TextureGallery;

// Draws a frame of the demo into the back buffer: the background color, the selected texture and the
// row of all of them.
//
// CVar sys.Sandbox.Thumbnail.Border: white frame of the selected thumbnail, as a fraction of it.
//
// Lifetime: the Device and the ThreadPool must outlive it.
// Threads: the thread that submits to the Device.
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

    // Records and executes. Between a successful BeginFrame of the swapchain and its Present.
    void Draw(const rhi::Swapchain& swapchain, rhi::Extent2D windowSize, const SandboxState& state);

private:
    explicit SandboxRenderer(rhi::Device& device) noexcept;

    nvrhi::IFramebuffer* GetFramebuffer(const rhi::Swapchain& swapchain);

    rhi::Device& m_device;
    // Declaration order matters: they are destroyed in reverse order.
    std::unique_ptr<rhi::SamplerCache> m_samplers;
    std::unique_ptr<rhi::BindlessTables> m_tables;
    std::unique_ptr<TextureGallery> m_gallery;
    std::unique_ptr<SandboxShaders> m_shaders;
    std::unique_ptr<QuadRenderer> m_quads;
    nvrhi::CommandListHandle m_commands;
    // Of the back buffers of the generation m_generation of the swapchain.
    std::unordered_map<nvrhi::ITexture*, nvrhi::FramebufferHandle> m_framebuffers;
    std::uint64_t m_generation = 0;
};

} // namespace reality::sandbox
