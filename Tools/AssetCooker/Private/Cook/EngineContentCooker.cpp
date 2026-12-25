#include <Cook/EngineContentCooker.h>

#include <Cook/SourceCatalog.h>
#include <Cook/SourceScanner.h>
#include <Texture/TextureLibrary.h>

#include <RealityAssetMeta/CookPolicyFile.h>

#include <RealityCore/Formats/AssetId.h>

#include <set>
#include <string>
#include <system_error>
#include <utility>

namespace reality::cooker
{

void EngineContentCooker::Cook(const CookRequest& request, const CookSettings& settings, const CookCache& cache,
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
    for (const CookedAsset& asset : assets)
    {
        given.insert(asset.path);
        used.insert(asset.dependencies.begin(), asset.dependencies.end());
    }
    std::vector<std::string> images;
    for (const std::string& image : sources.images)
    {
        const std::string path = catalog.GetIdentity(image) + ".dds";
        if (!given.contains(path) &&
            (!request.engineContentOnDemand || used.contains(core::AssetId::FromPath(path))))
        {
            images.push_back(image);
        }
    }
    const TextureLibrary textures(root, images, settings, &catalog);
    for (CookedAsset& asset : textures.Cook(pool, cache, report))
    {
        asset.source.clear(); // Not a source of the project: it is out of its index.
        assets.push_back(std::move(asset));
    }
}

} // namespace reality::cooker
