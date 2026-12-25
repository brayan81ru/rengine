#pragma once

#include <chrono>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace reality::cooker
{

// Runs a tool of the Vulkan SDK.
class ShaderToolRunner
{
public:
    // true only if it ran and ended with the code 0. Otherwise error has the reason and what it wrote.
    static bool Run(const std::filesystem::path& tool, std::span<const std::string> arguments,
                    std::chrono::milliseconds timeout, std::string& error);

    // The same, with file as the last argument. It is given by name from its own folder, which becomes the
    // working directory meanwhile: spirv-val cannot open paths outside the code page of Windows. So the name
    // must be ASCII, and no other thread may depend on the working directory: calls of this function are serialized.
    static bool RunOnFile(const std::filesystem::path& tool, std::vector<std::string> arguments,
                          const std::filesystem::path& file, std::chrono::milliseconds timeout, std::string& error);
};

} // namespace reality::cooker
