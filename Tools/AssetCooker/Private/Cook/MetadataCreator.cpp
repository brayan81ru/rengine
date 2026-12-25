#include <Cook/MetadataCreator.h>

#include <Cook/SourceCatalog.h>
#include <Cook/SourceScanner.h>
#include <Import/ImportFile.h>

#include <RealityAssetMeta/AssetIdentity.h>
#include <RealityAssetMeta/AssetMetaFile.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <map>
#include <system_error>
#include <utility>

namespace reality::cooker
{

std::optional<std::vector<std::string>> MetadataCreator::Create(const std::filesystem::path& sourceDirectory,
                                                                const CookSettings& settings, CookReport& report)
{
    std::error_code error;
    const std::filesystem::path root = std::filesystem::canonical(sourceDirectory, error);
    if (error || !std::filesystem::is_directory(root, error))
    {
        report.AddError("the source directory does not exist");
        return std::nullopt;
    }
    const ScanResult sources = SourceScanner::Scan(root, report);
    SourceCatalog catalog;
    catalog.Load(root, sources, settings, report);
    if (report.HasErrors())
    {
        return std::nullopt;
    }

    std::map<std::string, assetmeta::AssetMeta> pending; // By source path.
    assetmeta::AssetIdentityIndex index = catalog.GetIndex();
    for (const std::string& path : catalog.GetSourcePaths())
    {
        if (catalog.HasMetadataFile(path))
        {
            continue;
        }
        assetmeta::AssetMeta meta = *catalog.Find(path);
        report.SetContext(path);
        if (!assetmeta::AssetIdentity::IsValid(meta.m_identity))
        {
            report.AddError("its path is not a valid asset path: rename it");
            continue;
        }
        pending.emplace(path, std::move(meta));
    }

    std::vector<std::string> converted;
    for (const std::string& importPath : sources.imports)
    {
        report.SetContext(importPath);
        const std::string model = importPath.substr(0, importPath.size() - ImportFile::kExtension.size());
        if (catalog.Find(model) == nullptr)
        {
            report.AddWarning("it has no model with that name: it is ignored");
            continue;
        }
        const auto relative = core::Paths::FromUtf8(importPath);
        const std::uintmax_t size = relative ? std::filesystem::file_size(root / *relative, error) : 0;
        const auto text = relative && !error && size <= settings.maxSourceBytes
                              ? core::FileSystem::ReadBinary(root / *relative)
                              : std::nullopt;
        if (!text)
        {
            report.AddError("cannot read the file, or it is larger than sys.Cooker.MaxSourceFileMB");
            continue;
        }
        const auto file = ImportFile::Read(*text, report);
        if (!file)
        {
            continue;
        }
        assetmeta::AssetMeta& meta = pending.try_emplace(model, *catalog.Find(model)).first->second;
        auto& importSettings = std::get<assetmeta::ModelImportSettings>(meta.m_import);
        if (importSettings.m_materialMode == assetmeta::ModelMaterialMode::External)
        {
            report.AddError("\"" + model + ".rmeta\" already has the slots of the model: delete the .rimport");
            continue;
        }
        importSettings.m_materialMode = assetmeta::ModelMaterialMode::External;
        for (const ImportSlot& slot : file->slots)
        {
            importSettings.m_materials.push_back(
                {!slot.key.name, slot.key.name.value_or(std::string()), slot.key.occurrence, slot.material});
        }
        converted.push_back(importPath);
    }
    report.SetContext({});
    if (report.HasErrors())
    {
        return std::nullopt;
    }

    std::vector<std::string> written;
    for (const auto& [path, meta] : pending)
    {
        const std::string metaPath = path + std::string(assetmeta::AssetMetaFile::kExtension);
        const auto relative = core::Paths::FromUtf8(metaPath);
        if (!relative ||
            !core::FileSystem::WriteText(root / *relative, assetmeta::AssetMetaFile::Write(catalog.GetTypes(), meta)))
        {
            report.AddError("cannot write \"" + metaPath + "\"");
            return std::nullopt;
        }
        written.push_back(metaPath);
    }
    // Once their slots are in the .rmeta.
    for (const std::string& importPath : converted)
    {
        if (!std::filesystem::remove(root / *core::Paths::FromUtf8(importPath), error))
        {
            report.AddError("cannot delete \"" + importPath + "\"");
            return std::nullopt;
        }
    }
    return written;
}

} // namespace reality::cooker
