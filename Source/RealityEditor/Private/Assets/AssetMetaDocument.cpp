#include <RealityEditor/Assets/AssetMetaDocument.h>

#include <RealityAssetMeta/AssetImporterKinds.h>
#include <RealityAssetMeta/AssetMetaFile.h>
#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

namespace reality::editor
{
namespace
{

constexpr std::uintmax_t kMaxMetaSize = 4ull * 1024ull * 1024ull;

std::optional<std::filesystem::path> MetaFileOf(const std::filesystem::path& root, std::string_view sourcePath)
{
    std::string name(sourcePath);
    name += assetmeta::AssetMetaFile::kExtension;
    const auto relative = core::Paths::FromUtf8(name);
    return relative ? std::optional(root / *relative) : std::nullopt;
}

// What the disk says now: the default one without file. Empty, with the reasons, if it cannot be read.
std::optional<assetmeta::AssetMeta> ReadMeta(const core::TypeRegistry& types, const std::filesystem::path& root,
                                             std::string_view sourcePath, std::vector<std::string>& errors)
{
    const std::optional<std::filesystem::path> file = MetaFileOf(root, sourcePath);
    std::error_code error;
    const bool exists = file && std::filesystem::exists(*file, error);
    if (!file || error)
    {
        errors.push_back(std::string(sourcePath) + ".rmeta cannot be read");
        return std::nullopt;
    }
    if (!exists)
    {
        auto meta = assetmeta::AssetMetaFile::MakeDefault(sourcePath);
        if (!meta)
        {
            errors.push_back(std::string(sourcePath) + " is not the source of an asset");
        }
        return meta;
    }
    const std::uintmax_t size = std::filesystem::file_size(*file, error);
    const auto text = error || size > kMaxMetaSize ? std::nullopt : core::FileSystem::ReadText(*file);
    std::vector<std::string> reasons;
    auto meta = text ? assetmeta::AssetMetaFile::Read(types, sourcePath, *text, reasons) : std::nullopt;
    if (!meta)
    {
        errors.push_back(std::string(sourcePath) + ".rmeta cannot be read"
                         + (reasons.empty() ? "" : ": " + reasons.front()));
    }
    return meta;
}

} // namespace

std::unique_ptr<AssetMetaDocument> AssetMetaDocument::Open(const core::TypeRegistry& types,
                                                           std::filesystem::path sourceRoot,
                                                           std::span<const std::string> sourcePaths,
                                                           assetmeta::CookPolicy policy,
                                                           std::vector<std::string>& errors)
{
    std::vector<EditedAssetMeta> assets;
    assets.reserve(sourcePaths.size());
    for (const std::string& path : sourcePaths)
    {
        auto meta = ReadMeta(types, sourceRoot, path, errors);
        if (!meta)
        {
            continue;
        }
        if (!assets.empty() && assets.front().m_meta.m_importer != meta->m_importer)
        {
            errors.push_back(path + " is of another importer");
            continue;
        }
        const PropertyObject object{assets.size() + 1};
        assets.push_back({object, path, *meta, std::move(*meta)});
    }
    if (assets.empty() || assets.size() != sourcePaths.size())
    {
        return nullptr;
    }
    assetmeta::AssetCookSettings defaults =
        assetmeta::AssetMetaTypes::MakeCookSettings(assets.front().m_meta.m_importer);
    return std::unique_ptr<AssetMetaDocument>(new AssetMetaDocument(types, std::move(sourceRoot), std::move(policy),
                                                                    std::move(defaults), std::move(assets)));
}

AssetMetaDocument::AssetMetaDocument(const core::TypeRegistry& types, std::filesystem::path sourceRoot,
                                     assetmeta::CookPolicy policy, assetmeta::AssetCookSettings defaults,
                                     std::vector<EditedAssetMeta> assets)
    : m_types(types)
    , m_sourceRoot(std::move(sourceRoot))
    , m_policy(std::move(policy))
    , m_defaults(std::move(defaults))
    , m_assets(std::move(assets))
    , m_source(m_types, m_policy, m_defaults, m_assets)
{
}

bool AssetMetaDocument::IsModified() const
{
    return std::ranges::any_of(m_assets,
                               [](const EditedAssetMeta& asset) { return asset.m_meta != asset.m_saved; });
}

std::vector<std::string> AssetMetaDocument::Apply(std::vector<std::string>& errors)
{
    m_session.Finish();
    std::vector<std::string> applied;
    for (EditedAssetMeta& asset : m_assets)
    {
        if (asset.m_meta == asset.m_saved)
        {
            continue;
        }
        const auto disk = ReadMeta(m_types, m_sourceRoot, asset.m_sourcePath, errors);
        if (!disk)
        {
            continue;
        }
        if (*disk != asset.m_saved)
        {
            errors.push_back(asset.m_sourcePath + ".rmeta changed on disk: revert to read it again");
            continue;
        }
        const auto file = MetaFileOf(m_sourceRoot, asset.m_sourcePath);
        if (!file || !core::FileSystem::WriteText(*file, assetmeta::AssetMetaFile::Write(m_types, asset.m_meta)))
        {
            errors.push_back(asset.m_sourcePath + ".rmeta cannot be written");
            continue;
        }
        asset.m_saved = asset.m_meta;
        applied.push_back(asset.m_sourcePath);
    }
    return applied;
}

void AssetMetaDocument::Revert()
{
    m_session.Cancel();
    for (EditedAssetMeta& asset : m_assets)
    {
        asset.m_meta = asset.m_saved;
    }
    m_history.Clear();
}

} // namespace reality::editor
