#pragma once

namespace reality::rendercore
{

struct ComputePipelineRequest;
struct GraphicsPipelineRequest;

// Whether two requests make the same pipeline. NVRHI cannot compare the raster and depth stencil states, so
// they are compared field by field.
//
// Threads: safe from any thread.
class PipelineRequestEquality
{
public:
    static bool AreEqual(const GraphicsPipelineRequest& a, const GraphicsPipelineRequest& b) noexcept;
    static bool AreEqual(const ComputePipelineRequest& a, const ComputePipelineRequest& b) noexcept;
};

} // namespace reality::rendercore
