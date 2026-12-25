#pragma once

#include <Shader/ShaderTools.h>

#include <chrono>
#include <filesystem>

namespace reality::cooker
{

// The DXC, spirv-val and Shaders/ that the cooker was built with, unless the command line gives others.
//
// Stateless.
class ShaderToolDefaults
{
public:
    ShaderToolDefaults() = delete;

    // An empty path: the one of the build.
    static ShaderTools MakeTools(const std::filesystem::path& compiler, const std::filesystem::path& validator,
                                 std::chrono::milliseconds timeout);
    static std::filesystem::path GetShaderDirectory(const std::filesystem::path& given);
};

} // namespace reality::cooker
