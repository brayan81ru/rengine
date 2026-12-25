#include <Import/ImportedAssetMeta.h>

#include <RealityAssetMeta/AssetMetaFile.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <cstddef>
#include <span>

namespace reality::cooker
{

ImportedAssetMeta::ImportedAssetMeta(const std::filesystem::path& root, const SourceCatalog& catalog)
    : m_root(root), m_catalog(catalog), m_index(catalog.GetIndex())
{
}

std::string ImportedAssetMeta::Add(const std::string& sourcePath, const std::string& wanted,
                                   std::vector<PendingFile>& files)
{
    auto meta = assetmeta::AssetMetaFile::MakeDefault(sourcePath);
    if (!meta)
    {
        return wanted;
    }
    const std::string metaPath = sourcePath + std::string(assetmeta::AssetMetaFile::kExtension);
    if (const auto relative = core::Paths::FromUtf8(metaPath))
    {
        const auto text = core::FileSystem::ReadText(m_root / *relative);
        std::vector<std::string> errors;
        const auto left = text ? assetmeta::AssetMetaFile::Read(m_catalog.GetTypes(), sourcePath, *text, errors)
                               : std::nullopt;
        if (left && m_index.Add(left->m_importer, sourcePath, left->m_identity))
        {
            return left->m_identity;
        }
    }
    const std::string extension = sourcePath.substr(sourcePath.find_last_of('.'));
    meta->m_identity = m_index.MakeUnique(meta->m_importer, wanted + extension);
    m_index.Add(meta->m_importer, sourcePath, meta->m_identity);
    const std::string text = assetmeta::AssetMetaFile::Write(m_catalog.GetTypes(), *meta);
    const auto bytes = std::as_bytes(std::span(text.data(), text.size()));
    files.push_back({metaPath, {bytes.begin(), bytes.end()}});
    return meta->m_identity;
}

} // namespace reality::cooker
