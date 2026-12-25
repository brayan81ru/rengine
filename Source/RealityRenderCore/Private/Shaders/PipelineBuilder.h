#pragma once

#include <RealityRenderCore/Shaders/PipelineKey.h>

#include <nvrhi/nvrhi.h>

#include <string>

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

// One attempt at creating a pipeline.
template <typename Handle>
struct PipelineBuildResult
{
    Handle handle{}; // Null if it failed.
    std::string reason{}; // Why it failed.
    PipelineKey key{}; // Only if it did not fail.
    double milliseconds = 0.0; // In the driver.
};

// Loads the shaders of a request, checks them against it and creates the pipeline. It never throws.
//
// Lifetime: the Device and the ShaderLibrary must outlive it.
// Threads: safe from any thread, several at once: it has no state of its own.
class PipelineBuilder
{
public:
    PipelineBuilder(rhi::Device& device, ShaderLibrary& shaders) noexcept;

    PipelineBuildResult<nvrhi::GraphicsPipelineHandle> Build(const GraphicsPipelineRequest& request) const noexcept;
    PipelineBuildResult<nvrhi::ComputePipelineHandle> Build(const ComputePipelineRequest& request) const noexcept;
    // Without rhi::DeviceFeature::MeshShader it fails before loading any shader.
    PipelineBuildResult<nvrhi::MeshletPipelineHandle> Build(const MeshletPipelineRequest& request) const noexcept;

private:
    // The reason why it could not be created, or empty.
    std::string Create(const GraphicsPipelineRequest& request,
                       PipelineBuildResult<nvrhi::GraphicsPipelineHandle>& result) const;
    std::string Create(const ComputePipelineRequest& request,
                       PipelineBuildResult<nvrhi::ComputePipelineHandle>& result) const;
    std::string Create(const MeshletPipelineRequest& request,
                       PipelineBuildResult<nvrhi::MeshletPipelineHandle>& result) const;

    rhi::Device& m_device;
    ShaderLibrary& m_shaders;
};

} // namespace reality::rendercore
