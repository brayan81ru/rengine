#pragma once

#include "../../RealityCore/FakeAssetSource.h"
#include "Image.h"
#include "MaterialBuilder.h"
#include "MeshSource.h"

#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRenderCore/RDG/RdgCompiledGraph.h>
#include <RealityRenderCore/RDG/RdgCompiler.h>
#include <RealityRenderCore/RDG/RdgExecutor.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/GeneratedShaderSource.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderCore/Shaders/ShaderDirectory.h>
#include <RealityRenderCore/Shaders/ShaderLibrary.h>
#include <RealityRenderCore/Transient/TransientResourcePool.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <nvrhi/nvrhi.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reality::rhi
{
class Device;
}

// What a frame needs around the renderer, and a scene whose assets are in memory.
struct SceneFixture
{
    // A camera at the origin that looks along -Z, with a field of view of 90 degrees and its near plane at kNear.
    static constexpr float kNear = 0.5f;

    // pipelineWorkers: they create the pipelines. nullptr: Request creates them before it returns.
    explicit SceneFixture(reality::rhi::Device& usedDevice, std::uint32_t size = 64,
                          reality::core::ThreadPool* pipelineWorkers = nullptr);

    // Announce the asset in the next frame. The name gives the id.
    reality::core::AssetId AddMesh(const std::string& name, const MeshSource& mesh);
    reality::core::AssetId AddMesh(const std::string& name, const std::vector<std::byte>& file);
    reality::core::AssetId AddMaterial(const std::string& name, const MaterialBuilder& material);
    reality::core::AssetId AddTexture(const std::string& name, const std::vector<std::byte>& file);
    // RGBA8, not sRGB.
    reality::core::AssetId AddTexture(const std::string& name, std::uint32_t width, std::uint32_t height,
                                      std::span<const std::array<std::uint8_t, 4>> texels);

    // With an objectId that no other one has had.
    reality::renderer::MeshProxy& AddInstance(reality::core::AssetId mesh, reality::core::AssetId material,
                                              const glm::dvec3& position);

    // A texture to draw to and read back.
    nvrhi::TextureHandle CreateTarget(reality::rhi::Extent2D extent, nvrhi::Format format) const;

    // Runs a frame: prepare, which uploads things and may be empty, and then the graph that declare fills. Then the
    // contents of the targets, one after another in readbacks.
    void RunFrame(const std::function<void()>& prepare,
                  const std::function<void(reality::rendercore::RenderGraph&)>& declare,
                  std::span<const nvrhi::TextureHandle> targets, std::vector<std::vector<std::byte>>& readbacks);

    reality::rhi::Device& device;
    reality::rhi::FramesInFlight frames;
    std::unique_ptr<reality::rhi::BindlessTables> tables;
    reality::rhi::SamplerCache samplers;
    reality::rendercore::ShaderDirectory directory;
    reality::rendercore::GeneratedShaderSource generated;
    reality::rendercore::ShaderLibrary shaders;
    reality::rendercore::PipelineLibrary pipelines;

    reality::rendercore::RenderGraph graph;
    reality::rendercore::RdgCompiler compiler;
    reality::rendercore::RdgCompiledGraph compiled;
    reality::rendercore::TransientResourcePool pool;
    reality::rendercore::RdgExecutor executor;
    reality::rendercore::RdgExecutor* usedExecutor = &executor; // A test may give another one, such as with a timer.
    nvrhi::CommandListHandle commands;
    double cpuMilliseconds = 0.0; // Of the last RunFrame: to declare, compile and record the graph.

    FakeAssetSource source;
    reality::core::ThreadPool workers{1};
    reality::core::AssetLoader loader{source, workers};
    reality::renderer::SceneProxy scene;
    std::uint64_t nextObjectId = 1;
};
