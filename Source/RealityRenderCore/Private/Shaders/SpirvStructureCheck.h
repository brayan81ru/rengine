#pragma once

#include <cstddef>
#include <span>
#include <string>

namespace reality::rendercore
{

// Rejects what SPIRV-Reflect must not see: it has asserts that abort on some damaged modules. Checks that the
// instructions fit, that there is one entry point, and that the functions, which come last, are all there, so
// that a truncated module is rejected. It is not a validator: spirv-val checks the shaders at build time.
//
// Threads: safe from any thread.
class SpirvStructureCheck
{
public:
    // Empty if the module is complete. spirv must be aligned to 4 bytes.
    static std::string Check(std::span<const std::byte> spirv);
};

} // namespace reality::rendercore
