#pragma once

#include <RealityRenderCore/Shaders/ShaderBindingType.h>

#include <cstdint>
#include <string>

namespace reality::rendercore
{

// A resource that a shader uses.
struct ShaderBinding
{
    static constexpr std::uint32_t kUnbounded = 0;

    std::uint32_t set = 0;     // Index of the layout in the pipeline.
    std::uint32_t binding = 0; // Slot of the layout item plus its nvrhi::VulkanBindingOffsets.
    std::uint32_t count = 1;   // Elements of an array, or kUnbounded for the bindless tables.
    ShaderBindingType type = ShaderBindingType::ConstantBuffer;
    std::string name; // For messages only. Empty if the shader was stripped.

    bool operator==(const ShaderBinding&) const = default;
};

} // namespace reality::rendercore
