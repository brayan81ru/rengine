#include <Import/ModelAssetImporter.h>

#include <Cook/SourceCatalog.h>
#include <Cook/SourceScanner.h>
#include <Import/ImportFile.h>
#include <Import/ImportedAssetMeta.h>
#include <Import/ImportedTextureBinder.h>
#include <Import/SceneImporter.h>
#include <Material/ImportedMaterialDescriber.h>
#include <Output/LogicalPath.h>

#include <RealityAssetMeta/AssetMetaFile.h>
#include <RealityAssetMeta/Material/MaterialSourceFile.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <cstddef>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace reality::cooker
{

namespace
{

bool IsSlotOf(const assetmeta::ModelMaterialSlot& slot, const ImportSlotKey& key)
{
    return slot.m_isUnnamed == !key.name && slot.m_name == key.name.value_or(std::string()) &&
           slot.m_occurrence == key.occurrence;
}

assetmeta::MaterialSource ToSource(const ImportedMaterial& material,
                                   std::vector<assetmeta::MaterialSourceTexture> textures)
{
    const assetmeta::MaterialDescription description = ImportedMaterialDescriber::Describe(material);
    assetmeta::MaterialSource source;
    source.m_shader = description.m_shader;
    source.m_blendMode = description.m_blendMode;
    source.m_twoSided = description.m_twoSided;
    if (description.m_blendMode == core::MaterialBlendMode::Masked)
    {
        source.m_alphaCutoff = description.m_alphaCutoff;
    }
    for (const assetmeta::MaterialDescription::Parameter& value : description.m_parameters)
    {
        source.m_parameters.push_back({value.m_name, value.m_value, static_cast<std::uint32_t>(value.m_type)});
    }
    source.m_textures = std::move(textures);
    return source;
}

// False if a file would be replaced or would be written outside the source directory, through a link.
bool CanWrite(const std::filesystem::path& root, const PendingFile& file, bool mayExist, CookReport& report)
{
    const auto relative = core::Paths::FromUtf8(file.path);
    std::error_code error;
    if (relative && LogicalPath::IsValid(file.path))
    {
        const std::filesystem::path target = std::filesystem::weakly_canonical(root / *relative, error);
        const std::filesystem::path inside = target.lexically_relative(root);
        if (!error && !inside.empty() && *inside.begin() != "..")
        {
            if (mayExist || !std::filesystem::exists(root / *relative, error))
            {
                return true;
            }
            report.AddError("\"" + file.path + "\" already exists and is not replaced");
            return false;
        }
    }
    report.AddError("\"" + file.path + "\" cannot be written in the source directory");
    return false;
}

PendingFile TextFile(std::string path, const std::string& text)
{
    const auto bytes = std::as_bytes(std::span(text.data(), text.size()));
    return {std::move(path), {bytes.begin(), bytes.end()}};
}

} // namespace

std::optional<ModelImportResult> ModelAssetImporter::Import(const std::filesystem::path& sourceDirectory,
                                                            std::string_view modelPath, const CookSettings& settings,
                                                            CookReport& report)
{
    std::error_code error;
    const std::filesystem::path root = std::filesystem::canonical(sourceDirectory, error);
    if (error || !std::filesystem::is_directory(root, error))
    {
        report.AddError("the source directory does not exist");
        return std::nullopt;
    }
    std::string path(modelPath);
    std::replace(path.begin(), path.end(), '\\', '/');
    report.SetContext(path);
    const std::string stem = path.substr(0, path.find_last_of('.'));
    if (!LogicalPath::IsValid(path) || !LogicalPath::IsValid(stem))
    {
        report.AddError("the model must be named by its path inside the source directory, in printable ASCII");
        return std::nullopt;
    }
    const ScanResult sources = SourceScanner::Scan(root, report);
    const auto source = std::find_if(sources.models.begin(), sources.models.end(),
                                     [&path](const SourceFile& file) { return file.relativePath == path; });
    if (source == sources.models.end())
    {
        report.AddError("there is no .glb or .obj with that path, with that case, in the source directory");
        return std::nullopt;
    }

    if (std::binary_search(sources.imports.begin(), sources.imports.end(),
                           path + std::string(ImportFile::kExtension)))
    {
        report.AddError("it has a .rimport: run AssetCooker --source <dir> --create-metadata first");
        return std::nullopt;
    }
    SourceCatalog catalog;
    catalog.Load(root, sources, settings, report);
    if (report.HasErrors())
    {
        return std::nullopt;
    }
    report.SetContext(path);
    const std::string identity = catalog.GetIdentity(path);
    assetmeta::AssetMeta meta = *catalog.Find(path);
    auto& importSettings = std::get<assetmeta::ModelImportSettings>(meta.m_import);

    const std::optional<ImportedModel> model = SceneImporter::Import(root, *source, settings, report);
    if (!model)
    {
        return std::nullopt;
    }
    for (const assetmeta::ModelMaterialSlot& slot : importSettings.m_materials)
    {
        if (std::none_of(model->parts.begin(), model->parts.end(),
                         [&slot](const ImportedPart& part) { return IsSlotOf(slot, part.key); }))
        {
            report.AddWarning("the model no longer has the slot of the material \"" + slot.m_name +
                              "\": it is kept in the .rmeta");
        }
    }

    // The names that the slots have taken: "<identity>/<name>.rmat", or "Materials/<name>.rmat" if they come from a
    // .rimport.
    const std::string materialFolder = stem + "/Materials/";
    const std::string prefix = LogicalPath::ToLower(identity) + "/";
    std::vector<std::string> usedNames;
    for (const assetmeta::ModelMaterialSlot& slot : importSettings.m_materials)
    {
        std::string name = LogicalPath::ToLower(slot.m_material);
        if (name.starts_with(prefix))
        {
            name = name.substr(prefix.size(), name.find_last_of('.') - prefix.size());
            usedNames.push_back(name.starts_with("materials/") ? name.substr(10) : name);
        }
    }

    ImportedAssetMeta metadata(root, catalog);
    ImportedTextureBinder textures(root, *source, sources, *model, stem + "/Textures", identity, catalog, metadata,
                                   settings, report);
    std::vector<PendingFile> materials;
    bool isChanged = false;
    for (const ImportedPart& part : model->parts)
    {
        if (std::any_of(importSettings.m_materials.begin(), importSettings.m_materials.end(),
                        [&part](const assetmeta::ModelMaterialSlot& slot) { return IsSlotOf(slot, part.key); }))
        {
            continue;
        }
        assetmeta::ModelMaterialSlot slot{!part.key.name, part.key.name.value_or(std::string()), part.key.occurrence,
                                          {}};
        if (part.material)
        {
            const std::string name =
                LogicalPath::UniqueFileName(part.material->name, part.material->sourceIndex, usedNames);
            const std::string wanted = LogicalPath::ToLower(materialFolder + name);
            const auto isWanted = [&wanted](const std::string& other) {
                const std::string lower = LogicalPath::ToLower(other);
                return lower == wanted + ".rmaterial" || lower == wanted + ".rmatinst" ||
                       lower == wanted + ".rmatgraph";
            };
            const auto existing = std::find_if(sources.materials.begin(), sources.materials.end(), isWanted);
            const auto graph = std::find_if(sources.graphs.begin(), sources.graphs.end(), isWanted);
            if (existing != sources.materials.end() || graph != sources.graphs.end())
            {
                const std::string& found = graph != sources.graphs.end() ? *graph : *existing;
                report.AddWarning("\"" + found + "\" already exists: it is used as it is");
                slot.m_material = catalog.GetIdentity(found) + ".rmat";
            }
            else
            {
                const std::string file = materialFolder + name + ".rmaterial";
                const assetmeta::MaterialSource material = ToSource(*part.material, textures.Bind(*part.material));
                materials.push_back(TextFile(file, assetmeta::MaterialSourceFile::Write(material)));
                slot.m_material = metadata.Add(file, identity + "/" + name, materials) + ".rmat";
            }
        }
        importSettings.m_materials.push_back(std::move(slot));
        importSettings.m_materialMode = assetmeta::ModelMaterialMode::External;
        isChanged = true;
    }

    // Textures, then the materials that name them, and the slots that name those at the end.
    std::vector<PendingFile> files = std::move(textures.GetFiles());
    std::move(materials.begin(), materials.end(), std::back_inserter(files));
    for (const PendingFile& pending : files)
    {
        CanWrite(root, pending, false, report);
    }
    if (isChanged)
    {
        files.push_back(TextFile(path + std::string(assetmeta::AssetMetaFile::kExtension),
                                 assetmeta::AssetMetaFile::Write(catalog.GetTypes(), meta)));
        CanWrite(root, files.back(), catalog.HasMetadataFile(path), report);
    }
    if (report.HasErrors())
    {
        return std::nullopt;
    }

    ModelImportResult result;
    for (const PendingFile& pending : files)
    {
        const std::filesystem::path target = root / *core::Paths::FromUtf8(pending.path);
        if (!core::FileSystem::CreateDirectories(target.parent_path()) ||
            !core::FileSystem::WriteBinary(target, pending.data))
        {
            report.AddError("cannot write \"" + pending.path + "\"");
            return std::nullopt;
        }
        result.writtenFiles.push_back(pending.path);
    }
    report.SetContext({});
    result.slots = std::move(importSettings.m_materials);
    return result;
}

} // namespace reality::cooker
