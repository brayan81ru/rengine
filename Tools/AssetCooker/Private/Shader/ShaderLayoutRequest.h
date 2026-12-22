#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace reality::cooker
{

// The C++ header of the layouts of one HLSL file.
struct ShaderLayoutRequest
{
    std::string name; // Path of the HLSL file in Shaders/, without extension, such as "Sandbox/Quad".
    std::filesystem::path header;
    std::filesystem::path stamp; // Written on every success: the header only when it changes.
    std::vector<std::filesystem::path> shaders; // Every .spv built from that file.
};

} // namespace reality::cooker
