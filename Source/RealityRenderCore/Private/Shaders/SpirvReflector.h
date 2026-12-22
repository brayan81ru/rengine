#pragma once

#include <RealityRenderCore/Shaders/ShaderReflection.h>

#include <cstddef>
#include <optional>
#include <span>
#include <string>

namespace reality::rendercore
{

// Reads the interface of a SPIR-V module with SPIRV-Reflect. Its .cpp is the only file that includes that
// library.
//
// Threads: safe from any thread.
class SpirvReflector
{
public:
    // Nothing, with the reason in error, if it is not valid SPIR-V, does not have exactly one entry point, or
    // uses something that ShaderReflection cannot describe. Never crashes because of truncated data.
    //
    // spirv must be aligned to 4 bytes, as the storage of any std::vector is (asserted).
    static std::optional<ShaderReflection> Reflect(std::span<const std::byte> spirv, std::string& error);
};

} // namespace reality::rendercore
