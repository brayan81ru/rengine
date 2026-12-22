#pragma once

#include <chrono>
#include <filesystem>
#include <string>

namespace reality::cooker
{

// The programs of the Vulkan SDK that the shader cooker runs, and how.
struct ShaderTools
{
    std::filesystem::path compiler;  // dxc. Empty in the layouts command, which does not compile.
    std::filesystem::path validator; // spirv-val.
    std::string targetEnvironment;   // Such as "vulkan1.3".
    std::chrono::milliseconds timeout{}; // For each run. Positive.
};

} // namespace reality::cooker
