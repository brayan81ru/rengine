#include <Cook/Cooker.h>

#include <Cook/FontCooker.h>
#include <Cook/ModelCooker.h>
#include <Cook/SceneFileCooker.h>
#include <Cook/SourceScanner.h>
#include <Cook/StandaloneMaterialCooker.h>
#include <Material/MaterialWriter.h>
#include <Output/AssetPathRegistry.h>
#include <Output/ManifestWriter.h>
#include <Texture/TextureEncoder.h>
#include <Texture/TextureLibrary.h>

#include <RealityCore/Formats/ManifestFormat.h>
#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Threading/ThreadPool.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <exception>
#include <iterator>
#include <optional>
#include <set>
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
    if (pending.material.parent != core::AssetId{})
    {
        asset.dependencies.push_back(pending.material.parent);
    }
    std::sort(asset.dependencies.begin(), asset.dependencies.end());
    asset.dependencies.erase(std::unique(asset.dependencies.begin(), asset.dependencies.end()),
                             asset.dependencies.end());
    asset.bytes = MaterialWriter::Write(pending.material, std::move(records));
    return asset;
}

} // namespace

bool Cooker::Run(const CookRequest& request, const CookSettings& settings, CookReport& report,
                 const core::MaterialShaderRegistry* shaders)
{
    core::MaterialShaderRegistry engineShaders;
    if (shaders == nullptr)
    {
        core::CoreMaterialShaders::Register(engineShaders);
        engineShaders.Freeze();
        shaders = &engineShaders;
    }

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
    if (sources.models.empty() && sources.images.empty() && sources.fonts.empty() && sources.scenes.empty() &&
        sources.materials.empty())
    {
        report.AddError(
            "there is no model nor image under the source directory, nor any font, scene, prefab or material");
    }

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
    // After the models: an instance may name one of their materials, and use one of their embedded textures.
    StandaloneMaterialCooker::Cook(sourceRoot, sources.materials, settings, *shaders, textures, materials, report);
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
    std::vector<std::size_t> scenes; // Positions in assets.
    for (const std::string& scene : sources.scenes)
    {
        report.SetContext(scene);
        if (std::optional<CookedAsset> asset = SceneFileCooker::Cook(sourceRoot, scene, settings, report))
        {
            scenes.push_back(assets.size());
            assets.push_back(std::move(*asset));
        }
    }
    report.SetContext({});
    AssetPathRegistry paths;
    for (const CookedAsset& asset : assets)
    {
        paths.Add(asset.path, report);
    }
    // A scene or a prefab that names what is not there could not be loaded.
    std::set<core::AssetId> ids;
    for (const CookedAsset& asset : assets)
    {
        ids.insert(core::AssetId::FromPath(asset.path));
    }
    for (const std::size_t index : scenes)
    {
        report.SetContext(assets[index].path);
        for (const core::AssetId dependency : assets[index].dependencies)
        {
            if (!ids.contains(dependency))
            {
                std::array<char, 17> text{};
                std::to_chars(text.data(), text.data() + 16, dependency.m_value, 16);
                report.AddError(std::string("it depends on an asset that is not cooked, with id ") + text.data());
            }
        }
    }
    report.SetContext({});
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
