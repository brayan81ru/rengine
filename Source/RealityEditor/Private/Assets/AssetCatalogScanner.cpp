#include <RealityEditor/Assets/AssetCatalogScanner.h>

#include <RealityAssetMeta/AssetIdentity.h>
#include <RealityAssetMeta/AssetIdentityIndex.h>
#include <RealityAssetMeta/AssetImporterKinds.h>
#include <RealityAssetMeta/AssetIndexFile.h>
#include <RealityAssetMeta/AssetMetaFile.h>
#include <RealityCore/Assets/LooseAssetSource.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityEditor/Assets/CookedHashes.h>

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <string_view>
#include <system_error>
#include <utility>

namespace reality::editor
{
namespace
{

using assetmeta::AssetImporterKind;

constexpr std::uintmax_t kMaxMetaSize = 4ull * 1024ull * 1024ull;
constexpr std::uintmax_t kMaxIndexSize = 256ull * 1024ull * 1024ull;

struct Source
{
    std::filesystem::path file{};
    std::string path{}; // With the prefix of its root.
    AssetImporterKind kind = AssetImporterKind::Material;
    assetmeta::AssetMeta meta{};
    std::filesystem::path metaFile{};
    bool hasMeta = false;
    bool isValid = true; // Its .rmeta could be read, or it has none.
};

std::optional<std::string> ReadLimited(const std::filesystem::path& file, std::uintmax_t limit)
{
    std::error_code error;
    const std::uintmax_t size = std::filesystem::file_size(file, error);
    return error || size > limit ? std::nullopt : core::FileSystem::ReadText(file);
}

core::AssetType TypeOf(AssetImporterKind kind) noexcept
{
    switch (kind)
    {
    case AssetImporterKind::Model: return core::AssetType::Mesh;
    case AssetImporterKind::Texture: return core::AssetType::Texture;
    case AssetImporterKind::Font: return core::AssetType::Font;
    case AssetImporterKind::Material: return core::AssetType::Material;
    case AssetImporterKind::Scene: return core::AssetType::Scene;
    case AssetImporterKind::Prefab: return core::AssetType::Prefab;
    }
    return core::AssetType::Unknown;
}

std::string_view ExtensionOf(AssetImporterKind kind) noexcept
{
    switch (kind)
    {
    case AssetImporterKind::Model: return ".rmesh";
    case AssetImporterKind::Texture: return ".dds";
    case AssetImporterKind::Font: return ".rfont";
    case AssetImporterKind::Material: return ".rmat";
    case AssetImporterKind::Scene: return ".rscene";
    case AssetImporterKind::Prefab: return ".rprefab";
    }
    return "";
}

std::string FolderOf(std::string_view path)
{
    const std::size_t slash = path.rfind('/');
    return std::string(path.substr(0, slash == std::string_view::npos ? 0 : slash));
}

std::string NameOf(std::string_view path)
{
    path.remove_prefix(path.rfind('/') + 1);
    return std::string(path.substr(0, path.rfind('.')));
}

void AddFolder(std::set<std::string>& folders, std::string folder)
{
    while (!folder.empty() && folders.insert(folder).second)
    {
        folder = FolderOf(folder);
    }
}

void Walk(const AssetSourceRoot& root, std::vector<Source>& sources, std::set<std::string>& folders,
          std::vector<std::string>& warnings)
{
    std::error_code error;
    std::filesystem::recursive_directory_iterator iterator(
        root.m_directory, std::filesystem::directory_options::skip_permission_denied, error);
    if (error)
    {
        warnings.push_back("cannot read the sources of " + core::Paths::ToUtf8(root.m_directory).value_or("?"));
        return;
    }
    if (!root.m_prefix.empty())
    {
        AddFolder(folders, root.m_prefix.substr(0, root.m_prefix.size() - 1));
    }
    for (; iterator != std::filesystem::recursive_directory_iterator(); iterator.increment(error))
    {
        if (error)
        {
            break;
        }
        const auto relative = core::Paths::ToUtf8(iterator->path().lexically_relative(root.m_directory));
        if (!relative)
        {
            continue;
        }
        std::string path = root.m_prefix + *relative;
        if (iterator->is_directory(error))
        {
            AddFolder(folders, std::move(path));
            continue;
        }
        const auto kind = assetmeta::AssetImporterKinds::FromSourcePath(path);
        if (!kind)
        {
            continue;
        }
        Source source;
        source.file = iterator->path();
        source.metaFile = iterator->path();
        source.metaFile += std::string(assetmeta::AssetMetaFile::kExtension);
        source.path = std::move(path);
        source.kind = *kind;
        sources.push_back(std::move(source));
    }
}

void ReadMeta(Source& source, const core::TypeRegistry& types, std::vector<std::string>& warnings)
{
    std::error_code error;
    source.hasMeta = std::filesystem::exists(source.metaFile, error);
    if (source.hasMeta)
    {
        std::vector<std::string> errors;
        const auto text = ReadLimited(source.metaFile, kMaxMetaSize);
        auto meta = text ? assetmeta::AssetMetaFile::Read(types, source.path, *text, errors) : std::nullopt;
        if (meta)
        {
            source.meta = std::move(*meta);
            return;
        }
        source.isValid = false;
        warnings.push_back(source.path + ".rmeta cannot be read" + (errors.empty() ? "" : ": " + errors.front()));
    }
    if (auto meta = assetmeta::AssetMetaFile::MakeDefault(source.path))
    {
        source.meta = std::move(*meta);
    }
    source.meta.m_identity = assetmeta::AssetIdentity::FromSourcePath(source.path);
}

// Gives each source an identity of its own, and writes the .rmeta that are missing or were copies.
void Identify(std::vector<Source>& sources, const core::TypeRegistry& types, std::vector<std::string>& warnings)
{
    // Those whose identity is their place go first: the other one with it is the copy. New ones go last.
    std::vector<Source*> order;
    order.reserve(sources.size());
    for (Source& source : sources)
    {
        order.push_back(&source);
    }
    const auto rank = [](const Source& source) {
        if (!source.hasMeta)
        {
            return 2;
        }
        return source.meta.m_identity == assetmeta::AssetIdentity::FromSourcePath(source.path) ? 0 : 1;
    };
    std::ranges::stable_sort(order, {}, [&rank](const Source* source) { return rank(*source); });

    assetmeta::AssetIdentityIndex index;
    for (Source* const source : order)
    {
        bool isWritten = !source->hasMeta;
        if (!index.Add(source->kind, source->path, source->meta.m_identity))
        {
            const std::string taken = source->meta.m_identity;
            source->meta.m_identity = index.MakeUnique(source->kind, source->path);
            static_cast<void>(index.Add(source->kind, source->path, source->meta.m_identity));
            warnings.push_back(source->path + " had the identity of another asset, \"" + taken + "\": now it is \""
                               + source->meta.m_identity + "\"");
            isWritten = source->isValid;
        }
        if (isWritten && assetmeta::AssetIdentity::IsValid(source->meta.m_identity)
            && !core::FileSystem::WriteText(source->metaFile, assetmeta::AssetMetaFile::Write(types, source->meta)))
        {
            warnings.push_back("cannot write " + source->path + ".rmeta");
        }
    }
}

void Add(AssetCatalogData& data, AssetCatalogEntry entry)
{
    if (data.m_byId.emplace(entry.m_id.m_value, data.m_entries.size()).second)
    {
        data.m_entries.push_back(std::move(entry));
    }
}

} // namespace

AssetCatalogData AssetCatalogScanner::Scan(const AssetCatalogDesc& desc, const core::TypeRegistry& types)
{
    AssetCatalogData data;
    std::set<std::string> folders;
    std::vector<Source> sources;
    for (const AssetSourceRoot& root : desc.m_roots)
    {
        Walk(root, sources, folders, data.m_warnings);
    }
    std::ranges::sort(sources, {}, &Source::path);
    for (Source& source : sources)
    {
        ReadMeta(source, types, data.m_warnings);
    }
    Identify(sources, types, data.m_warnings);

    std::vector<assetmeta::AssetIndexEntry> index;
    if (const auto text = desc.m_indexFile.empty() ? std::nullopt : ReadLimited(desc.m_indexFile, kMaxIndexSize))
    {
        std::vector<std::string> errors;
        if (auto read = assetmeta::AssetIndexFile::Read(*text, errors))
        {
            index = std::move(*read);
        }
        else if (!errors.empty())
        {
            data.m_warnings.push_back("index of the cooker: " + errors.front());
        }
    }
    // By the main output, which does not change when the source moves.
    std::map<std::string_view, const assetmeta::AssetIndexEntry*> cooked;
    for (const assetmeta::AssetIndexEntry& entry : index)
    {
        for (const std::string& output : entry.m_outputs)
        {
            cooked.emplace(output, &entry);
        }
    }

    core::AssetLoadError loadError = core::AssetLoadError::None;
    const auto manifestSource = desc.m_cookedDirectory.empty()
        ? nullptr
        : core::LooseAssetSource::Open(desc.m_cookedDirectory, loadError);
    std::map<std::string_view, core::AssetType> manifest;
    if (manifestSource)
    {
        const core::ManifestView& view = manifestSource->GetManifest();
        for (const core::ManifestEntry& entry : view.GetEntries())
        {
            manifest.emplace(view.GetPath(entry), entry.m_type);
        }
    }

    for (const Source& source : sources)
    {
        const std::string main = source.meta.m_identity + std::string(ExtensionOf(source.kind));
        AssetCatalogEntry entry;
        entry.m_id = core::AssetId::FromPath(main);
        entry.m_type = TypeOf(source.kind);
        entry.m_path = source.path;
        entry.m_name = NameOf(source.path);
        entry.m_folder = FolderOf(source.path);
        entry.m_cookedPath = main;
        entry.m_file = source.file;
        entry.m_isCooked = manifest.contains(main);
        Add(data, entry);

        const auto found = cooked.find(main);
        if (found == cooked.end())
        {
            continue;
        }
        const std::string stem = assetmeta::AssetIdentity::FromSourcePath(source.path);
        for (const std::string& output : found->second->m_outputs)
        {
            const std::string_view identity = source.meta.m_identity;
            if (output == main || !std::string_view(output).starts_with(identity) || output.size() <= identity.size())
            {
                continue;
            }
            const std::string_view suffix = std::string_view(output).substr(identity.size());
            const auto type = manifest.find(output);
            AssetCatalogEntry inside;
            inside.m_id = core::AssetId::FromPath(output);
            inside.m_type = type == manifest.end() ? core::AssetType::Unknown : type->second;
            inside.m_path = stem + std::string(suffix);
            inside.m_name = suffix.starts_with('/') ? NameOf(suffix) : NameOf(inside.m_path);
            inside.m_folder = entry.m_folder; // Beside its source.
            inside.m_cookedPath = output;
            inside.m_isCooked = type != manifest.end();
            Add(data, std::move(inside));
        }
    }
    // What no source explains.
    for (const auto& [path, type] : manifest)
    {
        AssetCatalogEntry entry;
        entry.m_id = core::AssetId::FromPath(path);
        if (data.m_byId.contains(entry.m_id.m_value))
        {
            continue;
        }
        entry.m_type = type;
        entry.m_path = path;
        entry.m_name = NameOf(path);
        entry.m_folder = FolderOf(path);
        entry.m_cookedPath = path;
        entry.m_isCooked = true;
        AddFolder(folders, entry.m_folder);
        Add(data, std::move(entry));
    }
    if (manifestSource)
    {
        const auto hashes = CookedHashes::Compute(manifestSource->GetManifest());
        for (AssetCatalogEntry& entry : data.m_entries)
        {
            const auto found = hashes.find(entry.m_id.m_value);
            entry.m_cookedHash = found == hashes.end() ? 0 : found->second;
        }
    }
    data.m_folders.assign(folders.begin(), folders.end());
    return data;
}

} // namespace reality::editor
