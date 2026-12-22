#pragma once

#include <RealityRenderCore/Shaders/ComputePipelineId.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineId.h>
#include <RealityRenderCore/Shaders/PipelineLibraryStats.h>
#include <RealityRenderCore/Shaders/PipelineStatus.h>

#include <memory>

namespace nvrhi
{
class IComputePipeline;
class IGraphicsPipeline;
}

namespace reality::rhi
{
class Device;
}

namespace reality::rendercore
{

class ShaderLibrary;
struct ComputePipelineRequest;
struct GraphicsPipelineRequest;

// Creates each different pipeline once. All the pipelines of the engine go through it.
//
// Requesting and using are separate steps, so that creation can move to workers without changing the callers:
// - Request when something is set up, such as a pass, a material, or after a change of formats; not for every
//   draw, because it compares the whole request. Today it creates the pipeline before returning, so what is
//   requested during the start is ready when it ends.
// - Get for every draw, which is only an array access. Whoever draws must handle that there is no pipeline,
//   by not drawing.
//
// What the driver compiles is kept between runs by rhi::PipelineCacheFile, which must be loaded before the
// first request.
//
// Ownership: whoever renders; one is enough. It owns the pipelines, and nothing is removed until it is
// destroyed. Command lists keep the ones they use alive until the GPU finishes.
// Lifetime: the Device and the ShaderLibrary must outlive it.
// Threads: one at a time, the one that records the frame.
class PipelineLibrary
{
public:
    PipelineLibrary(rhi::Device& device, ShaderLibrary& shaders);
    ~PipelineLibrary();

    PipelineLibrary(const PipelineLibrary&) = delete;
    PipelineLibrary& operator=(const PipelineLibrary&) = delete;

    // The id of the pipeline, the same one for equal requests. Never Invalid: if the pipeline cannot be
    // created, its status is Failed and the reason is logged as an error, once, with the keys of its shaders:
    // - ShaderLibrary could not give a shader.
    // - The layouts do not have something that a shader uses: a binding of a compatible type, visible to the
    //   stage and with enough elements, or enough bytes of push constants. What the shaders do not use may be
    //   there. Layouts with registerSpaceIsDescriptorSet are not supported, see rhi::BindlessTables.
    // - The input layout lacks a location that the vertex shader reads, or has a stride that is zero
    //   or not a multiple of 4, on any platform. See PortabilityCaps::minVertexStrideAlignment.
    // - The device lacks something: triangle fans, or turning depth clip off.
    // - NVRHI or the driver failed.
    GraphicsPipelineId Request(const GraphicsPipelineRequest& request);
    ComputePipelineId Request(const ComputePipelineRequest& request);

    // The id must come from this library (asserted).
    PipelineStatus GetStatus(GraphicsPipelineId id) const noexcept;
    PipelineStatus GetStatus(ComputePipelineId id) const noexcept;

    // nullptr unless the status is Ready. Ask for it again in every frame instead of keeping it.
    nvrhi::IGraphicsPipeline* Get(GraphicsPipelineId id) const noexcept;
    nvrhi::IComputePipeline* Get(ComputePipelineId id) const noexcept;

    PipelineLibraryStats GetStats() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::rendercore
