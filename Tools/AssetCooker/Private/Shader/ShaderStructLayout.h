#pragma once

#include <Shader/ShaderMemberLayout.h>

#include <cstdint>
#include <string>
#include <vector>

namespace reality::cooker
{

// A struct that C++ fills for a shader: push constants, a constant buffer or the element of a structured
// buffer.
struct ShaderStructLayout
{
    std::string name; // The one of the HLSL struct or cbuffer.
    std::uint32_t stride = 0; // Of the element of a structured buffer. 0 for constants.
    std::vector<ShaderMemberLayout> members;

    bool operator==(const ShaderStructLayout&) const = default;
};

} // namespace reality::cooker
