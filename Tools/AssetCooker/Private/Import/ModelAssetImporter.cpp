#include <Import/ModelAssetImporter.h>

#include <Cook/SourceScanner.h>
#include <Import/ImportFile.h>
#include <Import/ImportedTextureBinder.h>
#include <Import/SceneImporter.h>
#include <Material/ImportedMaterialDescriber.h>
#include <Material/MaterialSourceWriter.h>
#include <Output/LogicalPath.h>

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

std::optional<std::vector<std::byte>> ReadLimited(const std::filesystem::path& root, const std::string& path,
                                                  const CookSettings& settings, CookReport& report)
{
    const auto relative = core::Paths::FromUtf8(path);
    std::error_code error;
    const std::uintmax_t size = relative ? std::filesystem::file_size(root / *relative, error) : 0;
    if (!relative || error || size > settings.maxSourceBytes)
    {
        report.AddError("cannot read \"" + path + "\", or it is larger than sys.Cooker.MaxSourceFileMB");
        return std::nullopt;
    }
    auto data = core::FileSystem::ReadBinary(root / *relative);
    if (!data)
    {
        report.AddError("cannot read \"" + path + "\"");
    }
    return data;
}

SourceMaterial ToSource(const ImportedMaterial& material, std::vector<SourceTexture> textures)
{
    const MaterialDescription description = ImportedMaterialDescriber::Describe(material);
    SourceMaterial source;
    source.shader = description.shader;
    source.blendMode = description.blendMode;
    source.twoSided = description.twoSided;
    if (description.blendMode == core::MaterialBlendMode::Masked)
    {
        source.alphaCutoff = description.alphaCutoff;
    }
    for (const MaterialParameterValue& value : description.parameters)
    {
        const auto count = static_cast<std::size_t>(value.type);
        source.parameters.push_back(
            {value.name, std::vector<float>(value.value.begin(), value.value.begin() + count)});
    }
    source.textures = std::move(textures);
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

    const std::string importPath = path + std::string(ImportFile::kExtension);
    ImportFile file;
    const bool hasImportFile = std::binary_search(sources.imports.begin(), sources.imports.end(), importPath);
    if (hasImportFile)
    {
        const auto text = ReadLimited(root, importPath, settings, report);
        auto read = text ? ImportFile::Read(*text, report) : std::nullopt;
        if (!read)
        {
            return std::nullopt;
        }
        file = std::move(*read);
    }

    const std::optional<ImportedModel> model = SceneImporter::Import(root, *source, settings, report);
    if (!model)
    {
        return std::nullopt;
    }
    for (const ImportSlot& slot : file.slots)
    {
        if (std::none_of(model->parts.begin(), model->parts.end(),
                         [&slot](const ImportedPart& part) { return part.key == slot.key; }))
        {
            report.AddWarning("the model no longer has the slot of the material \"" + slot.key.name.value_or("") +
                              "\": it is kept in the .rimport");
        }
    }

    // The names that the slots of the .rimport have taken.
    const std::string materialFolder = stem + "/Materials/";
    std::vector<std::string> usedNames;
    for (const ImportSlot& slot : file.slots)
    {
        if (LogicalPath::ToLower(slot.material).starts_with(LogicalPath::ToLower(materialFolder)))
        {
            usedNames.push_back(LogicalPath::ToLower(
                slot.material.substr(materialFolder.size(), slot.material.find_last_of('.') - materialFolder.size())));
        }
    }

    ImportedTextureBinder textures(root, *source, sources, *model, stem + "/Textures", settings, report);
    std::vector<PendingFile> materials;
    bool isChanged = false;
    for (const ImportedPart& part : model->parts)
    {
        if (file.Find(part.key) != nullptr)
        {
            continue;
        }
        ImportSlot slot;
        slot.key = part.key;
        if (part.material)
        {
            const std::string name =
                LogicalPath::UniqueFileName(part.material->name, part.material->sourceIndex, usedNames);
            const std::string wanted = LogicalPath::ToLower(materialFolder + name);
            const auto existing =
                std::find_if(sources.materials.begin(), sources.materials.end(), [&wanted](const std::string& other) {
                    const std::string lower = LogicalPath::ToLower(other);
                    return lower == wanted + ".rmaterial" || lower == wanted + ".rmatinst";
                });
            if (existing != sources.materials.end())
            {
                report.AddWarning("\"" + *existing + "\" already exists: it is used as it is");
                slot.material = existing->substr(0, existing->find_last_of('.')) + ".rmat";
            }
            else
            {
                slot.material = materialFolder + name + ".rmat";
                const SourceMaterial material = ToSource(*part.material, textures.Bind(*part.material));
                materials.push_back(
                    TextFile(materialFolder + name + ".rmaterial", MaterialSourceWriter::Write(material)));
            }
        }
        file.slots.push_back(std::move(slot));
        isChanged = true;
    }

    // Textures, then the materials that name them, and the .rimport that names those at the end.
    std::vector<PendingFile> files = std::move(textures.GetFiles());
    std::move(materials.begin(), materials.end(), std::back_inserter(files));
    for (const PendingFile& pending : files)
    {
        CanWrite(root, pending, false, report);
    }
    if (isChanged)
    {
        files.push_back(TextFile(importPath, file.Write()));
        CanWrite(root, files.back(), hasImportFile, report);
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
    result.slots = std::move(file.slots);
    return result;
}

} // namespace reality::cooker
