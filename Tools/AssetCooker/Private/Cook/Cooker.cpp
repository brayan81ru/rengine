#include <Cook/EngineContentCooker.h>
#include <Cook/Cooker.h>

#include <Cache/CookCache.h>
#include <Cook/FontCooker.h>
#include <Cook/MaterialGraphCooker.h>
#include <Cook/ModelCooker.h>
#include <Cook/PipelineProgramCollector.h>
#include <Cook/SceneFileCooker.h>
#include <Cook/SourceCatalog.h>
#include <Cook/SourceScanner.h>
#include <Cook/StandaloneMaterialCooker.h>
#include <Import/ImportFile.h>
#include <Material/GeneratedShaderCompiler.h>
#include <Material/MaterialAssetBuilder.h>
#include <Material/ShaderToolDefaults.h>
#include <Output/AssetPathRegistry.h>
#include <Output/ManifestWriter.h>
#include <Output/PipelineSetWriter.h>
#include <Texture/TextureEncoder.h>
#include <Texture/TextureLibrary.h>

#include <RealityAssetMeta/AssetImporterKinds.h>
#include <RealityAssetMeta/AssetIndexFile.h>

#include <RealityCore/Formats/ManifestFormat.h>
#include <RealityCore/Formats/PipelineSetFormat.h>
#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Threading/ThreadPool.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <exception>
#include <iterator>
#include <map>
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

// The materials that the .rmeta of the models name must be among those of the run.
void CheckAssignedMaterials(const std::vector<std::pair<std::string, std::string>>& assigned,
                            const std::vector<PendingMaterial>& materials, CookReport& report)
{
    std::set<std::string_view> paths;
    for (const PendingMaterial& material : materials)
    {
        paths.insert(material.path);
    }
    for (const auto& [model, path] : assigned)
    {
        if (!paths.contains(path))
        {
            report.SetContext(model + ".rmeta");
            report.AddError("the material \"" + path + "\" does not exist (paths are case sensitive)");
        }
    }
    report.SetContext({});
}

// Whether path is directory or inside it.
bool IsInside(const std::filesystem::path& path, const std::filesystem::path& directory)
{
    std::error_code error;
    const std::filesystem::path inner = std::filesystem::weakly_canonical(std::filesystem::absolute(path), error);
    const std::filesystem::path outer = std::filesystem::weakly_canonical(std::filesystem::absolute(directory), error);
    const std::filesystem::path relative = inner.lexically_relative(outer);
    return !relative.empty() && *relative.begin() != "..";
}

// What each source gave, in the order that the assets were made: the main one first.
bool WriteIndex(const std::filesystem::path& path, const SourceCatalog& catalog, const std::vector<CookedAsset>& assets)
{
    std::map<std::string, assetmeta::AssetIndexEntry> entries;
    for (const CookedAsset& asset : assets)
    {
        const assetmeta::AssetMeta* const meta = catalog.Find(asset.source);
        if (meta == nullptr)
        {
            continue;
        }
        assetmeta::AssetIndexEntry& entry = entries[asset.source];
        entry.m_sourcePath = asset.source;
        entry.m_importer = meta->m_importer;
        entry.m_outputs.push_back(asset.path);
    }
    std::vector<assetmeta::AssetIndexEntry> list;
    for (auto& [source, entry] : entries)
    {
        list.push_back(std::move(entry));
    }
    return (path.parent_path().empty() || core::FileSystem::CreateDirectories(path.parent_path())) &&
           core::FileSystem::WriteText(path, assetmeta::AssetIndexFile::Write(list));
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

    for (const auto& [name, path] : {std::pair("--index", &request.indexFile),
                                     std::pair("--cache", &request.cacheDirectory),
                                     std::pair("--shader-cache", &request.shaderCacheDirectory)})
    {
        if (!path->empty() && IsInside(*path, request.outputDirectory))
        {
            report.AddError(std::string(name) + " must be out of the output directory, which only has cooked assets");
            return false;
        }
    }

    const ScanResult sources = SourceScanner::Scan(sourceRoot, report);
    if (sources.models.empty() && sources.images.empty() && sources.fonts.empty() && sources.scenes.empty() &&
        sources.materials.empty() && sources.graphs.empty())
    {
        report.AddError(
            "there is no model nor image under the source directory, nor any font, scene, prefab or material");
    }
    for (const std::string& path : sources.imports)
    {
        report.SetContext(path);
        report.AddError(".rimport files are no longer used: run AssetCooker --source <dir> --create-metadata to move it "
                        "into the .rmeta of its model");
    }
    report.SetContext({});
    SourceCatalog catalog;
    catalog.Load(sourceRoot, sources, settings, report, request.policyFile);
    if (report.HasErrors() || !catalog.SelectTarget(request.platform, request.profile, report))
    {
        return false;
    }

    const CookCache cache(request.cacheDirectory);
    TextureLibrary textures(sourceRoot, sources.images, settings, &catalog);
    std::vector<CookedAsset> assets;
    std::vector<PendingMaterial> materials;
    std::vector<std::pair<std::string, std::string>> assigned; // Model and material that its .rmeta names.

    // The models with materials of their own first: the slots of the others may name them.
    std::vector<std::pair<const SourceFile*, const assetmeta::ModelImportSettings*>> models;
    for (const bool isExternal : {false, true})
    {
        for (const SourceFile& source : sources.models)
        {
            const auto& importSettings = std::get<assetmeta::ModelImportSettings>(catalog.Find(source.relativePath)->m_import);
            if ((importSettings.m_materialMode == assetmeta::ModelMaterialMode::External) == isExternal)
            {
                models.emplace_back(&source, &importSettings);
            }
        }
    }
    std::set<std::string, std::less<>> materialPaths; // Those that a slot may name.
    for (const std::string& path : sources.materials)
    {
        materialPaths.insert(catalog.GetIdentity(path) + ".rmat");
    }
    for (const std::string& path : sources.graphs)
    {
        materialPaths.insert(catalog.GetIdentity(path) + ".rmat");
    }
    const auto isMaterial = [&materialPaths](std::string_view path) { return materialPaths.contains(path); };
    for (const auto& [source, importSettings] : models)
    {
        report.SetContext(source->relativePath);
        const bool isExternal = importSettings->m_materialMode == assetmeta::ModelMaterialMode::External;
        assetmeta::ModelImportSettings resolved = *importSettings;
        for (assetmeta::ModelMaterialSlot& slot : resolved.m_materials)
        {
            if (!slot.m_material.empty())
            {
                slot.m_material = catalog.ResolveAssetPath(slot.m_material, isMaterial, report);
            }
        }
        try
        {
            const CookSettings modelSettings = catalog.Resolve(source->relativePath);
            if (std::optional<CookedModel> model = ModelCooker::Cook(
                    sourceRoot, *source, catalog.GetIdentity(source->relativePath), modelSettings,
                    isExternal ? &resolved : nullptr,
                    catalog.SerializeSettings(assetmeta::AssetImporterKind::Model, modelSettings), cache, textures,
                    report))
            {
                for (std::string& material : model->assignedMaterials)
                {
                    assigned.emplace_back(source->relativePath, std::move(material));
                }
                assets.push_back(std::move(model->mesh));
                for (PendingMaterial& material : model->materials)
                {
                    materialPaths.insert(material.path);
                    materials.push_back(std::move(material));
                }
            }
        }
        catch (const std::exception& exception)
        {
            report.AddError(std::string("unexpected failure: ") + exception.what());
        }
    }
    report.SetContext({});
    // Before the materials written by hand, whose instances may name a graph as their parent.
    if (!sources.graphs.empty())
    {
        std::filesystem::path shaderCache = request.shaderCacheDirectory;
        if (shaderCache.empty() && !request.cacheDirectory.empty())
        {
            shaderCache = request.cacheDirectory / "Shaders";
        }
        const GeneratedShaderCompiler compiler(
            ShaderToolDefaults::MakeTools(request.shaderCompiler, request.shaderValidator, settings.shaderTimeout),
            ShaderToolDefaults::GetShaderDirectory(request.shaderSourceDirectory), shaderCache);
        MaterialGraphCooker::Cook(sourceRoot, sources.graphs, settings, *shaders, compiler, textures, materials,
                                  catalog, report);
    }
    // After the models: an instance may name one of their materials, and use one of their embedded textures.
    StandaloneMaterialCooker::Cook(sourceRoot, sources.materials, settings, *shaders, textures, materials, catalog,
                                   report);
    if (!report.HasErrors())
    {
        CheckAssignedMaterials(assigned, materials, report);
    }
    // Compressing is the slow part: not worth it if the run already failed.
    if (report.HasErrors())
    {
        return false;
    }

    core::ThreadPool pool(settings.texture.workerCount != 0 ? settings.texture.workerCount
                                                            : core::ThreadPool::GetDefaultWorkerCount());
    for (CookedAsset& asset : textures.Cook(pool, cache, report))
    {
        assets.push_back(std::move(asset));
    }
    for (const std::string& font : sources.fonts)
    {
        report.SetContext(font);
        try
        {
            const CookSettings fontSettings = catalog.Resolve(font);
            for (CookedAsset& asset : FontCooker::Cook(
                     sourceRoot, font, catalog.GetIdentity(font), fontSettings,
                     catalog.SerializeSettings(assetmeta::AssetImporterKind::Font, fontSettings), cache, pool, report))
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
        assets.push_back(MaterialAssetBuilder::Build(material, textures));
        assets.back().source = material.source;
    }
    std::vector<std::size_t> scenes; // Positions in assets.
    for (const std::string& scene : sources.scenes)
    {
        report.SetContext(scene);
        if (std::optional<CookedAsset> asset = SceneFileCooker::Cook(sourceRoot, scene, settings, report))
        {
            // Named after its identity, with its extension.
            asset->path = catalog.GetIdentity(scene) + scene.substr(scene.find_last_of('.'));
            asset->source = scene;
            scenes.push_back(assets.size());
            assets.push_back(std::move(*asset));
        }
    }
    report.SetContext({});
    EngineContentCooker::Cook(request, settings, *shaders, cache, pool, assets, report);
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
    PipelineProgramCollector pipelines(*shaders, report, request.requirePrograms);
    for (const CookedAsset& asset : assets)
    {
        if (asset.type == core::AssetType::Material)
        {
            pipelines.AddMaterial(asset.path, asset.bytes);
        }
    }
    if (!request.pipelineListFile.empty())
    {
        pipelines.AddList(request.pipelineListFile);
    }
    if (!request.shaderDirectory.empty())
    {
        pipelines.CheckShaders(request.shaderDirectory);
    }
    report.SetContext({});
    const std::vector<core::MaterialProgramRef> programs = pipelines.GetPrograms();
    if (programs.size() > core::PipelineSetFormat::kMaxPrograms)
    {
        report.AddError("there are too many material programs: " + std::to_string(programs.size()));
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
    // Without programs there is no file, and the one of a previous run would not be true.
    const std::string pipelineSet(core::PipelineSetFormat::kFileName);
    if (programs.empty())
    {
        std::filesystem::remove(request.outputDirectory / pipelineSet, error);
    }
    else if (!WriteAsset(request.outputDirectory, pipelineSet, PipelineSetWriter::Write(programs), report))
    {
        return false;
    }
    if (!WriteAsset(request.outputDirectory, std::string(core::ManifestFormat::kFileName), manifest, report))
    {
        return false;
    }
    if (!request.indexFile.empty() && !WriteIndex(request.indexFile, catalog, assets))
    {
        report.AddError("cannot write the index");
        return false;
    }
    return true;
}

} // namespace reality::cooker
