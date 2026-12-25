#pragma once

#include <RealityRenderCore/Shaders/ShaderReflection.h>

#include <nvrhi/nvrhi.h>

namespace reality::rendercore
{

// A shader loaded by ShaderLibrary. It never changes: a new version of the file would be another Shader.
struct Shader
{
    nvrhi::ShaderHandle handle{}; // Never null.
    ShaderReflection reflection{};
    std::uint64_t contentHash = 0; // Fnv1a64 of its SPIR-V, the same in every run. See PipelineKey.
};

} // namespace reality::rendercore
