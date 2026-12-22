#pragma once

#include <RealityRenderCore/Shaders/ShaderBinding.h>

#include <nvrhi/nvrhi.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reality::rendercore
{

// The interface of a compiled shader, read from its SPIR-V.
struct ShaderReflection
{
    std::string entry;
    nvrhi::ShaderType stage = nvrhi::ShaderType::None;

    // Only what the entry point uses, sorted by set and binding. The same place may appear more than once:
    // the arrays of Bindless.hlsli share theirs.
    std::vector<ShaderBinding> bindings;

    std::uint32_t pushConstantBytes = 0; // From offset 0 to the end of the last member. 0: none.

    // Locations of the attributes that a vertex shader reads, in order; without built-ins such as
    // SV_VertexID. Empty in the other stages. NVRHI numbers the attributes of a layout from 0, in order.
    std::vector<std::uint32_t> vertexInputLocations;

    std::array<std::uint32_t, 3> threadGroupSize{}; // Zeros unless the stage is Compute.
};

} // namespace reality::rendercore
