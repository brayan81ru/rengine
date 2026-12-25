#pragma once

#include <RealityAssetMeta/MaterialGraph/MaterialGraphDiagnostic.h>
#include <RealityCore/Material/GeneratedMaterialShader.h>
#include <Shader/ShaderTools.h>

#include <filesystem>
#include <optional>
#include <vector>

namespace reality::assetmeta
{
struct CompiledMaterialGraph;
}

namespace reality::core
{
class MaterialShaderRegistry;
}

namespace reality::cooker
{

// Compiles the shader of a material graph with DXC, one entry point after another, with the options of ShaderCompiler: the
// result is the same as that of a shader of the build.
//
// Its cache is a directory: a file for each result, named after the hash of the HLSL, of every file of Shaders/ that it
// includes, of the target and of the version of DXC, and written atomically. The preview of the editor and the cook share
// it, so saving what is already on the screen does not run DXC again. It can be deleted at any moment.
//
// Ownership: a run of the cooker. Threads: Compile is safe from any thread, several at once.
class GeneratedShaderCompiler
{
public:
    // includeDirectory: Shaders/ of the engine. cacheDirectory: may be empty, without cache.
    GeneratedShaderCompiler(ShaderTools tools, std::filesystem::path includeDirectory,
                            std::filesystem::path cacheDirectory);

    // Empty, with the messages of DXC in diagnostics (DxcMessageMapper), if it does not compile.
    std::optional<core::GeneratedMaterialShader> Compile(const assetmeta::CompiledMaterialGraph& graph,
                                                         const core::MaterialShaderRegistry& shaders,
                                                         std::vector<assetmeta::MaterialGraphDiagnostic>& diagnostics) const;

private:
    ShaderTools m_tools;
    std::filesystem::path m_includeDirectory;
    std::filesystem::path m_cacheDirectory;
};

} // namespace reality::cooker
