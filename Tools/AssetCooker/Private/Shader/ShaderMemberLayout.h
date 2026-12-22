#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace reality::cooker
{

// A member of a struct of a shader, as its SPIR-V lays it out. Offsets and sizes in bytes.
struct ShaderMemberLayout
{
    std::string name;
    std::uint32_t offset = 0;      // From the start of its struct.
    std::uint32_t size = 0;        // Of all its elements if it is an array.
    std::uint32_t arrayStride = 0; // 0: not an array.
    std::uint32_t dimensions = 0;  // Of the array.
    std::vector<ShaderMemberLayout> members; // Of the struct that it is, or that its elements are.

    bool operator==(const ShaderMemberLayout&) const = default;
};

} // namespace reality::cooker
