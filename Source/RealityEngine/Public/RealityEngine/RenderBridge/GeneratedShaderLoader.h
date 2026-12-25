#pragma once

#include <RealityCore/Material/GeneratedMaterialShader.h>
#include <RealityCore/Material/MaterialProgramRef.h>

#include <span>
#include <string>
#include <vector>

namespace reality::core
{
class AssetLoader;
class MaterialShaderRegistry;
} // namespace reality::core

namespace reality::engine
{

// Finds the generated shaders that a list of programs names, before any material is loaded: Pipelines.rpipelines has only
// their names, and their code is in the .rmat of each one. With them, SceneRenderer::Prewarm creates those pipelines at
// start, like the others, and an exported game waits for none while it is played.
//
// Stateless. Threads: any. It blocks on the disk: the startup calls it, not a frame.
class GeneratedShaderLoader
{
public:
    GeneratedShaderLoader() = delete;

    // The programs whose shader is registered are ignored, and a repeated name is read once. An asset that is not there or
    // cannot be used is left out, with the reason added to warnings: its material will say it again when it is loaded.
    static std::vector<core::GeneratedMaterialShader> Load(const core::AssetLoader& loader,
                                                           std::span<const core::MaterialProgramRef> programs,
                                                           const core::MaterialShaderRegistry& shaders,
                                                           std::vector<std::string>& warnings);
};

} // namespace reality::engine
