#pragma once

#include <cstdint>
#include <string>

namespace reality::rendercore
{

// A preprocessor macro that a shader was compiled with.
struct ShaderDefine
{
    std::string name; // An HLSL identifier.
    std::uint32_t value = 0;

    bool operator==(const ShaderDefine&) const = default;
};

} // namespace reality::rendercore
