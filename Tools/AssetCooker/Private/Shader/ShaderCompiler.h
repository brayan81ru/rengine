#pragma once

#include <Shader/ShaderCompileRequest.h>
#include <Shader/ShaderTools.h>

#include <string>

namespace reality::cooker
{

// Compiles HLSL to SPIR-V with dxc, validates it with spirv-val and writes what it depends on.
//
// The options of dxc are the ones of rendercore::HlslCompiler, which recompiles at run time: both must give
// the same bytes (Tests/RealityRenderCore/HlslCompilerTest.cpp).
class ShaderCompiler
{
public:
    // Warnings are errors. On failure, with the messages of the tool in error, the output is not replaced.
    static bool Compile(const ShaderCompileRequest& request, const ShaderTools& tools, std::string& error);
};

} // namespace reality::cooker
