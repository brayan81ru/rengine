#include <Cook/Cooker.h>

#include <Cook/FontCooker.h>
#include <Cook/ModelCooker.h>
#include <Cook/SourceScanner.h>
#include <Material/MaterialWriter.h>
#include <Output/AssetPathRegistry.h>
#include <Output/ManifestWriter.h>
#include <Texture/TextureEncoder.h>
#include <Texture/TextureLibrary.h>

#include <RealityCore/Formats/ManifestFormat.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Threading/ThreadPool.h>

#include <algorithm>
#include <exception>
#include <iterator>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace reality::cooker
{

namespace
{

bool WriteAsset(const std::filesystem::path& root, const std::string& path, const std::vector<std::byte>& bytes,
                CookReport& report)
{
    const auto relative = core::Paths::FromUtf8(path);
    if (relative)
    {
        const std::filesystem::path target = root / *relative;
        if (core::FileSystem::CreateDirectories(target.parent_path()) && core::FileSystem::WriteBinary(target, bytes))
        {
            return true;
        }
    }
    report.AddError("cannot write \"" + path + "\" in the output directory");
    return false;
}

// The .rmat of a material, now that its textures have their paths.
CookedAsset WriteMaterial(const PendingMaterial& pending, const TextureLibrary& textures)
{
    CookedAsset asset;
    asset.path = pending.path;
    asset.type = core::AssetType::Material;
    std::vector<MaterialWriter::Texture> records;
    for (const BoundTexture& bound : pending.textures)
    {
        core::MaterialTexture record;
        record.m_texture = core::AssetId::FromPath(textures.GetPath(bound.source, bound.variant));
        record.m_addressU = bound.addressU;
        record.m_addressV = bound.addressV;
        record.m_filter = bound.filter;
        record.m_texCoordSet = bound.texCoordSet;
        records.emplace_back(bound.name, record);
        asset.dependencies.push_back(record.m_texture);
    }
    std::sort(asset.dependencies.begin(), asset.dependencies.end());
    asset.dependencies.erase(std::unique(asset.dependencies.begin(), asset.dependencies.end()),
                             asset.dependencies.end());
    asset.bytes = MaterialWriter::Write(pending.material, std::move(records));
    return asset;
}

} // namespace

bool Cooker::Run(const CookRequest& request, const CookSettings& settings, CookReport& report)
{
    std::error_code error;
    const std::filesystem::path sourceRoot = std::filesystem::canonical(request.sourceDirectory, error);
    if (error || !std::filesystem::is_directory(sourceRoot, error))
    {
        report.AddError("the source directory does not exist");
        return false;
    }

    const std::string settingsError = TextureEncoder::GetSettingsError(settings.texture);
    if (!settingsError.empty())
    {
        report.AddError(settingsError);
        return false;
    }

    const ScanResult sources = SourceScanner::Scan(sourceRoot, report);
    if (sources.models.empty() && sources.images.empty() && sources.fonts.empty())
    {
        report.AddError("there is no model nor image under the source directory, nor any font");
    }
    for (const std::string& scene : sources.scenes)
    {
        report.SetContext(scene);
        report.AddWarning("not cooked: this cooker does not support scenes nor prefabs yet (Ticket 6.10)");
    }
    report.SetContext({});

    TextureLibrary textures(sourceRoot, sources.images, settings);
    std::vector<CookedAsset> assets;
    std::vector<PendingMaterial> materials;
    for (const SourceFile& source : sources.models)
    {
        report.SetContext(source.relativePath);
        try
        {
            if (std::optional<CookedModel> model = ModelCooker::Cook(sourceRoot, source, settings, textures, report))
            {
                assets.push_back(std::move(model->mesh));
                std::move(model->materials.begin(), model->materials.end(), std::back_inserter(materials));
            }
        }
        catch (const std::exception& exception)
        {
            report.AddError(std::string("unexpected failure: ") + exception.what());
        }
    }
    report.SetContext({});
    // Compressing is the slow part: not worth it if the run already failed.
    if (report.HasErrors())
    {
        return false;
    }

    core::ThreadPool pool(settings.texture.workerCount != 0 ? settings.texture.workerCount
                                                            : core::ThreadPool::GetDefaultWorkerCount());
    for (CookedAsset& asset : textures.Cook(pool, report))
    {
        assets.push_back(std::move(asset));
    }
    for (const std::string& font : sources.fonts)
    {
        report.SetContext(font);
        try
        {
            for (CookedAsset& asset : FontCooker::Cook(sourceRoot, font, settings, pool, report))
            {
                assets.push_back(std::move(asset));
            }
        }
        catch (const std::exception& exception)
        {
            report.AddError(std::string("unexpected failure: ") + exception.what());
        }
    }
    report.SetContext({});
    for (const PendingMaterial& material : materials)
    {
        assets.push_back(WriteMaterial(material, textures));
    }
    AssetPathRegistry paths;
    for (const CookedAsset& asset : assets)
    {
        paths.Add(asset.path, report);
    }
    if (report.HasErrors())
    {
        return false;
    }

    const std::vector<std::byte> manifest = ManifestWriter::Write(assets);
    for (const CookedAsset& asset : assets)
    {
        if (!WriteAsset(request.outputDirectory, asset.path, asset.bytes, report))
        {
            return false;
        }
    }
    return WriteAsset(request.outputDirectory, std::string(core::ManifestFormat::kFileName), manifest, report);
}

} // namespace reality::cooker
