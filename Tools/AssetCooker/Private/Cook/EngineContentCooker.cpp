#include <Cook/EngineContentCooker.h>

#include <Cook/CookedModel.h>
#include <Cook/ModelCooker.h>
#include <Cook/PendingMaterial.h>
#include <Cook/SourceCatalog.h>
#include <Cook/SourceScanner.h>
#include <Cook/StandaloneMaterialCooker.h>
#include <Material/MaterialAssetBuilder.h>
#include <Texture/TextureLibrary.h>

#include <RealityAssetMeta/AssetImporterKinds.h>
#include <RealityAssetMeta/CookPolicyFile.h>

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/EngineContent.h>

#include <algorithm>
#include <optional>
#include <set>
#include <string>
#include <system_error>
#include <utility>

namespace reality::cooker
{

void EngineContentCooker::Cook(const CookRequest& request, const CookSettings& settings,
                               const core::MaterialShaderRegistry& shaders, const CookCache& cache,
                               core::ThreadPool& pool, std::vector<CookedAsset>& assets, CookReport& report)
{
    if (request.engineContentDirectory.empty())
    {
        return;
    }
    std::error_code error;
    const std::filesystem::path root = std::filesystem::canonical(request.engineContentDirectory, error);
    if (error || !std::filesystem::is_directory(root, error))
    {
        report.AddError("the directory of the engine content does not exist");
        return;
    }
    const ScanResult sources = SourceScanner::Scan(root, report);
    SourceCatalog catalog;
    // The profiles are those of the project.
    catalog.Load(root, sources, settings, report,
                 request.policyFile.empty()
                     ? request.sourceDirectory / std::string(assetmeta::CookPolicyFile::kFileName)
                     : request.policyFile);
    if (report.HasErrors() || !catalog.SelectTarget(request.platform, request.profile, report))
    {
        return;
    }

    std::set<std::string> given;
    std::set<core::AssetId> used;
    const auto use = [&used](const CookedAsset& asset) {
        used.insert(asset.dependencies.begin(), asset.dependencies.end());
        if (asset.needsDefaultMaterial)
        {
            used.insert(core::EngineContent::kDefaultMaterial);
        }
    };
    for (const CookedAsset& asset : assets)
    {
        given.insert(asset.path);
        use(asset);
    }
    const auto isWanted = [&](const std::string& path) {
        return !given.contains(path) &&
               (!request.engineContentOnDemand || used.contains(core::AssetId::FromPath(path)));
    };
    const auto add = [&](CookedAsset asset) {
        asset.source.clear(); // Not a source of the project: it is out of its index.
        use(asset);
        assets.push_back(std::move(asset));
    };

    // In the order in which they need each other: meshes, materials and textures.
    TextureLibrary textures(root, sources.images, settings, &catalog);
    for (const SourceFile& source : sources.models)
    {
        const std::string identity = catalog.GetIdentity(source.relativePath);
        if (!isWanted(identity + ".rmesh"))
        {
            continue;
        }
        report.SetContext(source.relativePath);
        const CookSettings modelSettings = catalog.Resolve(source.relativePath);
        std::optional<CookedModel> model = ModelCooker::Cook(
            root, source, identity, modelSettings, nullptr,
            catalog.SerializeSettings(assetmeta::AssetImporterKind::Model, modelSettings), cache, textures, report);
        if (model && !model->materials.empty())
        {
            report.AddError("a model of the engine content has no materials of its own");
        }
        else if (model)
        {
            add(std::move(model->mesh));
        }
    }
    report.SetContext({});
    std::vector<std::string> masters;
    for (const std::string& material : sources.materials)
    {
        if (isWanted(catalog.GetIdentity(material) + ".rmat"))
        {
            masters.push_back(material);
        }
    }
    std::vector<PendingMaterial> materials;
    StandaloneMaterialCooker::Cook(root, masters, settings, shaders, textures, materials, catalog, report);
    if (report.HasErrors())
    {
        return;
    }
    for (const PendingMaterial& material : materials)
    {
        add(MaterialAssetBuilder::Build(material, textures));
    }
    for (CookedAsset& asset : textures.Cook(pool, cache, report, isWanted))
    {
        add(std::move(asset));
    }

    const bool hasDefaultMaterial = std::any_of(assets.begin(), assets.end(), [](const CookedAsset& asset) {
        return asset.path == core::EngineContent::kDefaultMaterialPath;
    });
    for (CookedAsset& asset : assets)
    {
        const auto place = std::lower_bound(asset.dependencies.begin(), asset.dependencies.end(),
                                            core::EngineContent::kDefaultMaterial);
        if (hasDefaultMaterial && asset.needsDefaultMaterial &&
            (place == asset.dependencies.end() || *place != core::EngineContent::kDefaultMaterial))
        {
            asset.dependencies.insert(place, core::EngineContent::kDefaultMaterial);
        }
    }
}

} // namespace reality::cooker
