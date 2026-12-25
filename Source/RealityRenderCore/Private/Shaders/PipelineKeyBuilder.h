#pragma once

#include <RealityRenderCore/Shaders/PipelineKey.h>

#include <cstdint>
#include <span>

namespace reality::rendercore
{

struct ComputePipelineRequest;
struct GraphicsPipelineRequest;
struct MeshletPipelineRequest;

// The PipelineKey of a request. It hashes, field by field and with fixed sizes, never the memory of a struct, which has
// padding:
// - PipelineKey::kVersion and the kind of pipeline.
// - The content hash of each shader (Shader::contentHash, the Fnv1a64 of its SPIR-V), its stage and its entry point. Its
//   path and its macros are not there: two variants with the same code are the same pipeline.
// - Each binding layout by its contents, IBindingLayout::getDesc or getBindlessDesc, in the order of the sets.
// - The attributes of the input layout, the primitive type, the formats and samples of the targets.
// - The fields of nvrhi::RenderState that PipelineRequestEquality compares, blending only for the targets that exist.
//   -0.0 is hashed as 0.0.
//
// The GPU, the driver and the version of the engine are not part of it: the file of the cache already belongs to one GPU
// and driver, and a new engine only changes the pipelines whose shaders or state changed.
//
// Threads: any. It has no state. The layouts of a request never change.
class PipelineKeyBuilder
{
public:
    PipelineKeyBuilder() = delete;

    // shaderHashes: the content hashes, in the order of the fields of the request, with 0 for a shader that it does not
    // have.
    static PipelineKey Build(const GraphicsPipelineRequest& request, std::span<const std::uint64_t> shaderHashes);
    static PipelineKey Build(const ComputePipelineRequest& request, std::span<const std::uint64_t> shaderHashes);
    static PipelineKey Build(const MeshletPipelineRequest& request, std::span<const std::uint64_t> shaderHashes);
};

} // namespace reality::rendercore
