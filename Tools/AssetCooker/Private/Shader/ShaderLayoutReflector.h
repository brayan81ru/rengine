#pragma once

#include <Shader/ShaderStructLayout.h>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace reality::cooker
{

// Reads the structs of a SPIR-V module with SPIRV-Reflect.
class ShaderLayoutReflector
{
public:
    // spirv must have passed spirv-val (SPIRV-Reflect aborts on some damaged modules) and be aligned to
    // 4 bytes. Empty result, with the reason in error, if it cannot be read.
    static std::optional<std::vector<ShaderStructLayout>> Reflect(std::span<const std::byte> spirv,
                                                                  std::string& error);
};

} // namespace reality::cooker
