#pragma once

#include <Shader/ShaderTools.h>

#include <filesystem>
#include <span>
#include <string>

namespace reality::cooker
{

// "AssetCooker --compile-graph": only the shader of one graph, for the preview of the editor. It reads no project, so it takes
// what DXC takes.
//
//   --compile-graph <file.rmatgraph> --name <asset path of the .rmat> --output <file.rmat> [--shader-cache <dir>]
//
// The output is a .rmat with the program and the default values, and without assigned textures: the editor takes the
// program from it and writes the rest. It is written only if everything works.
//
// The standard output has a line for each diagnostic, which editor::GraphShaderJob reads:
//   graph-error <node id> <message>
//   graph-warning <node id> <message>
//
// Stateless.
class GraphPreviewCommand
{
public:
    GraphPreviewCommand() = delete;

    static bool IsRequested(std::span<const std::string> arguments) noexcept;

    // The exit code of the process: 0 if it was written, 1 if the graph has errors, 2 if the arguments, the files or the
    // tools fail. shaderDirectory: Shaders/ of the engine.
    static int Run(std::span<const std::string> arguments, const ShaderTools& tools,
                   const std::filesystem::path& shaderDirectory);
};

} // namespace reality::cooker
