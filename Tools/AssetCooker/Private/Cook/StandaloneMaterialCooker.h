#pragma once

#include <Cook/CookReport.h>
#include <Cook/CookSettings.h>
#include <Cook/PendingMaterial.h>
#include <Cook/SourceCatalog.h>
#include <Texture/TextureLibrary.h>

#include <RealityCore/Material/MaterialShaderRegistry.h>

#include <filesystem>
#include <string>
#include <vector>

namespace reality::cooker
{

// The materials written by hand: a .rmaterial is a master and a .rmatinst an instance. "Dir/Gold.rmaterial" and
// "Dir/Worn.rmatinst" give "Dir/Gold.rmat" and "Dir/Worn.rmat", named after their identities.
class StandaloneMaterialCooker
{
public:
    // relativePaths: of the .rmaterial and .rmatinst files, sorted. materials: those of the models, which an instance
    // may also name as its parent; the new ones are appended. The textures that they name are asked to the library.
    // A chain of instances is flattened: each one names the master and has the values of the whole chain.
    static void Cook(const std::filesystem::path& sourceRoot, const std::vector<std::string>& relativePaths,
                     const CookSettings& settings, const core::MaterialShaderRegistry& shaders,
                     TextureLibrary& textures, std::vector<PendingMaterial>& materials, const SourceCatalog& catalog,
                     CookReport& report);
};

} // namespace reality::cooker
