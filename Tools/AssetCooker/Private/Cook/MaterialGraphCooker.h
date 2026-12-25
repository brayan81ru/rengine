#pragma once

#include <Cook/CookReport.h>
#include <Cook/CookSettings.h>
#include <Cook/PendingMaterial.h>
#include <Cook/SourceCatalog.h>
#include <Texture/TextureLibrary.h>

#include <filesystem>
#include <string>
#include <vector>

namespace reality::core
{
class MaterialShaderRegistry;
}

namespace reality::cooker
{

class GeneratedShaderCompiler;

// The material graphs: "Dir/Brick.rmatgraph" gives the master "Dir/Brick.rmat", with its shader inside.
//
// They are cooked before StandaloneMaterialCooker, whose instances may name them as their parent and then take the
// parameters from PendingMaterial::shader.
class MaterialGraphCooker
{
public:
    // relativePaths: sorted. materials: the new ones are appended, in that order, although the shaders are compiled in
    // parallel. An error names the file and the node: "Dir/Brick.rmatgraph: node 7 (Math.Divide.Float): ...".
    static void Cook(const std::filesystem::path& sourceRoot, const std::vector<std::string>& relativePaths,
                     const CookSettings& settings, const core::MaterialShaderRegistry& shaders,
                     const GeneratedShaderCompiler& compiler, TextureLibrary& textures,
                     std::vector<PendingMaterial>& materials, const SourceCatalog& catalog, CookReport& report);
};

} // namespace reality::cooker
