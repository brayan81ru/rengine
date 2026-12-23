#pragma once

#include <string>
#include <vector>

namespace reality::cooker
{

// A parameter as a .rmaterial or .rmatinst writes it, not yet checked against a shader.
struct SourceParameter
{
    std::string name;
    std::vector<float> components; // 1 to 4, finite, without -0.
};

} // namespace reality::cooker
