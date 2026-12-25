#pragma once

#include <cstddef>

namespace reality::rendercore
{

struct ComputePipelineRequest;
struct GraphicsPipelineRequest;
struct MeshletPipelineRequest;

// Whether two requests make the same pipeline. NVRHI cannot compare the raster and depth stencil states, so
// they are compared field by field.
//
// Threads: safe from any thread.
class PipelineRequestEquality
{
public:
    static bool AreEqual(const GraphicsPipelineRequest& a, const GraphicsPipelineRequest& b) noexcept;
    static bool AreEqual(const ComputePipelineRequest& a, const ComputePipelineRequest& b) noexcept;
    static bool AreEqual(const MeshletPipelineRequest& a, const MeshletPipelineRequest& b) noexcept;

    // Equal requests have equal hashes. Only of some fields, for a lookup within a run: see PipelineKey for identity.
    static std::size_t Hash(const GraphicsPipelineRequest& request) noexcept;
    static std::size_t Hash(const ComputePipelineRequest& request) noexcept;
    static std::size_t Hash(const MeshletPipelineRequest& request) noexcept;
};

} // namespace reality::rendercore
