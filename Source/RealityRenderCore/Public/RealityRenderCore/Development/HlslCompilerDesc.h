#pragma once

#include <chrono>
#include <filesystem>
#include <string>

namespace reality::rendercore
{

// See HlslCompiler::GetBuildDesc for the values of this build.
struct HlslCompilerDesc
{
    std::filesystem::path compiler; // The dxc executable of the Vulkan SDK: others cannot emit SPIR-V.
    std::filesystem::path sourceRoot; // The Shaders/ folder of the repository. Includes start there.
    std::string shaderModel; // Such as "6_6".
    std::string targetEnvironment; // Such as "vulkan1.3".
    std::chrono::milliseconds timeout{}; // For each shader. Positive.
};

} // namespace reality::rendercore
