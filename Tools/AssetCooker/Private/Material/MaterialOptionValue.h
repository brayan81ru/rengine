#pragma once

#include <cstdint>
#include <string>

namespace reality::cooker
{

// A value that a material gives to a static option of its shader.
struct MaterialOptionValue
{
    std::string name;
    std::uint32_t value = 0;
};

} // namespace reality::cooker
