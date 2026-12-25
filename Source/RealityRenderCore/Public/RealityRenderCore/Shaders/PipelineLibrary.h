#pragma once

#include <RealityRenderCore/Shaders/ComputePipelineId.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineId.h>
#include <RealityRenderCore/Shaders/MeshletPipelineId.h>
#include <RealityRenderCore/Shaders/PipelineLibraryStats.h>
#include <RealityRenderCore/Shaders/PipelineProgress.h>
#include <RealityRenderCore/Shaders/PipelineStatus.h>
#include <RealityRenderCore/Shaders/PipelineUrgency.h>

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace nvrhi
{
class IComputePipeline;
class IGraphicsPipeline;
class IMeshletPipeline;
}

namespace reality::core
{
class ThreadPool;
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
struct MeshletPipelineRequest;
struct ShaderKey;

// Creates each different pipeline once. All the pipelines of the engine go through it.
//
// Requesting and using are separate steps, because workers may create the pipeline in between:
// - Request when something is set up, such as a pass, a material, or after a change of formats; not for every
//   draw, because it hashes and compares the request.
// - Update once per frame, before recording. A status only changes there, in WaitAll and in the calls to
//   Request and RequestNow, so a frame never sees two versions of the same pipeline.
// - Get for every draw, which is only an array access. Whoever draws must handle that there is no pipeline,
//   by giving a fallback or by not drawing.
//
// What the driver compiles is kept between runs by rhi::PipelineCacheFile, which must be loaded before the
// first request.
//
// With workers, Request never creates a pipeline in the calling thread: it queues it by its PipelineUrgency, see
// PipelineCompileQueue. Workers load the shaders and create the pipelines in tasks of TaskPriority::Background.
// Without a ThreadPool, everything is created before Request returns.
//
// CVars:
// - r.Pipelines.CreationMode: a PipelineCreationMode. Defaults to Precompile. It does not change how the library works:
//   whoever starts the game reads it to decide what to wait for.
// - r.Pipelines.LoadingWorkers and r.Pipelines.PlayingWorkers: how many workers create pipelines at once while loading
//   and while the game runs, read by the constructor and SetPlaying. 0: all but one, and a quarter; at least one.
//
// Ownership: whoever renders; one is enough. It owns the pipelines, and nothing is removed until it is
// destroyed. Command lists keep the ones they use alive until the GPU finishes.
// Lifetime: the Device, the ShaderLibrary and the ThreadPool must outlive it.
// Threads: one at a time, the one that records the frame. Not from a task of the pool.
class PipelineLibrary
{
public:
    // Without workers: everything is created before Request returns. For tools and tests.
    PipelineLibrary(rhi::Device& device, ShaderLibrary& shaders);
    PipelineLibrary(rhi::Device& device, ShaderLibrary& shaders, core::ThreadPool& workers);

    // Waits for the creations that have started. The others are dropped.
    ~PipelineLibrary();

    PipelineLibrary(const PipelineLibrary&) = delete;
    PipelineLibrary& operator=(const PipelineLibrary&) = delete;

    // The id of the pipeline, the same one for equal requests. Never Invalid: if the pipeline cannot be
    // created, its status is or becomes Failed and the reason is logged as an error, once, with the keys of
    // its shaders:
    // - ShaderLibrary could not give a shader.
    // - The layouts do not have something that a shader uses: a binding of a compatible type, visible to the
    //   stage and with enough elements, or enough bytes of push constants. What the shaders do not use may be
    //   there. Layouts with registerSpaceIsDescriptorSet are not supported, see rhi::BindlessTables.
    // - The input layout lacks a location that the vertex shader reads, or has a stride that is zero
    //   or not a multiple of 4, on any platform. See PortabilityCaps::minVertexStrideAlignment.
    // - The device lacks something: triangle fans, or turning depth clip off.
    // - NVRHI or the driver failed.
    // Asking again with a more urgent one raises it.
    GraphicsPipelineId Request(const GraphicsPipelineRequest& request,
                               PipelineUrgency urgency = PipelineUrgency::InUse);
    ComputePipelineId Request(const ComputePipelineRequest& request, PipelineUrgency urgency = PipelineUrgency::InUse);

    // The same as Required, but never Pending on return: for the startup screen, tools and tests. It blocks, also if
    // another Request left it in the hands of a worker.
    GraphicsPipelineId RequestNow(const GraphicsPipelineRequest& request);
    ComputePipelineId RequestNow(const ComputePipelineRequest& request);

    // The same for pipelines with a mesh shader, which also fail if the device does not have them, see
    // rhi::DeviceFeature::MeshShader. Update, WaitAll, Recreate and GetStats include them.
    MeshletPipelineId Request(const MeshletPipelineRequest& request, PipelineUrgency urgency = PipelineUrgency::InUse);
    MeshletPipelineId RequestNow(const MeshletPipelineRequest& request);
    PipelineStatus GetStatus(MeshletPipelineId id) const noexcept;
    nvrhi::IMeshletPipeline* Get(MeshletPipelineId id) const noexcept;

    // Makes a pipeline that is waiting go before. Nothing to do if it is that urgent already.
    void Raise(GraphicsPipelineId id, PipelineUrgency urgency);
    void Raise(ComputePipelineId id, PipelineUrgency urgency);
    void Raise(MeshletPipelineId id, PipelineUrgency urgency);

    // Switches between the limits of workers of loading and of playing. It starts loading.
    void SetPlaying(bool isPlaying);

    // The PipelineKey values that rhi::PipelineCacheFile already has. Before the first request: it tells apart what
    // GetProgress counts as known or compiled.
    void SetKnownKeys(std::span<const std::uint64_t> keys);

    // The known ones and those of every pipeline created since, strictly increasing: what the driver cache now has.
    std::vector<std::uint64_t> GetKeys() const;

    PipelineProgress GetProgress() const noexcept;

    // Adopts what the workers have finished. Once per frame, before the first Get. Never blocks.
    void Update();

    // Blocks until nothing is pending, and adopts it. For tools and tests, not for every frame: the calling thread helps,
    // by creating pipelines that no worker has started.
    void WaitAll();

    // Creates again, always in workers if there are any, every pipeline that uses one of the shaders, which
    // ShaderLibrary::Reload must have replaced before. The ids do not change. Each pipeline goes on being used
    // until Update adopts the new one. If the new one fails, it is logged, and the old one, if any, stays for
    // good. A creation in progress may have used the old shader, so its result is replaced too.
    void Recreate(std::span<const ShaderKey> shaders);

    // The id must come from this library (asserted).
    PipelineStatus GetStatus(GraphicsPipelineId id) const noexcept;
    PipelineStatus GetStatus(ComputePipelineId id) const noexcept;

    // nullptr unless the status is Ready. Ask for it again in every frame instead of keeping it.
    // For compute there is no fallback: skip the pass, or keep its last result.
    nvrhi::IGraphicsPipeline* Get(GraphicsPipelineId id) const noexcept;
    nvrhi::IComputePipeline* Get(ComputePipelineId id) const noexcept;

    // The pipeline of fallback if the status of id is Pending or Failed. nullptr if that one is not Ready
    // either. Create the fallback with RequestNow.
    //
    // The state of the draw does not change, so both requests must have the same layout objects in the same
    // order, input layout, primitive type and formats of the targets (asserted when it is used). Therefore
    // each family of pipelines has its own fallback, such as a flat color with the bindings of a material.
    nvrhi::IGraphicsPipeline* Get(GraphicsPipelineId id, GraphicsPipelineId fallback) const noexcept;

    PipelineLibraryStats GetStats() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::rendercore
