#include <RealityEditor/Assets/AssetFileOperations.h>

#include <RealityAssetMeta/AssetIdentity.h>
#include <RealityAssetMeta/AssetIdentityIndex.h>
#include <RealityAssetMeta/AssetImporterKinds.h>
#include <RealityAssetMeta/AssetMetaFile.h>
#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityCore/Assets/AssetPath.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Assets/AssetFileTransaction.h>

#include <algorithm>
#include <optional>
#include <set>
#include <system_error>
#include <vector>

namespace reality::editor
{
namespace
{

namespace fs = std::filesystem;
using assetmeta::AssetImporterKind;
using assetmeta::AssetImporterKinds;
using assetmeta::AssetMetaFile;

constexpr std::uintmax_t kMaxTextSize = 64ull * 1024ull * 1024ull;
constexpr const char* kNoFile = "This has no file of its own in the project.";

struct Item
{
    fs::path file{};
    fs::path root{};
    std::string path{}; // As given.
    bool isFolder = false;
};

std::string Lower(std::string text)
{
    for (char& c : text)
    {
        c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    }
    return text;
}

std::string Utf8(const fs::path& path)
{
    return core::Paths::ToUtf8(path).value_or(std::string());
}

std::string Join(std::string_view folder, std::string_view name)
{
    return std::string(folder) + (folder.empty() ? "" : "/") + std::string(name);
}

std::string_view ParentOf(std::string_view path) noexcept
{
    const std::size_t slash = path.rfind('/');
    return path.substr(0, slash == std::string_view::npos ? 0 : slash);
}

std::string_view LastPart(std::string_view path) noexcept
{
    return path.substr(path.rfind('/') + 1);
}

bool IsUnder(std::string_view path, std::string_view folder) noexcept
{
    return path == folder || (path.size() > folder.size() && path.starts_with(folder) && path[folder.size()] == '/');
}

bool IsEngine(std::string_view path)
{
    return IsUnder(Lower(std::string(path)), "engine");
}

fs::path MetaOf(const fs::path& file)
{
    fs::path meta = file;
    meta += std::string(AssetMetaFile::kExtension);
    return meta;
}

bool Exists(const fs::path& file)
{
    std::error_code error;
    return fs::exists(file, error);
}

// Whether file, once its links are followed, is inside of root.
bool IsInside(const fs::path& root, const fs::path& file)
{
    std::error_code error;
    const fs::path base = fs::weakly_canonical(root, error);
    const fs::path full = error ? fs::path() : fs::weakly_canonical(file, error);
    const fs::path relative = full.lexically_relative(base);
    return !error && !relative.empty() && *relative.begin() != ".." && relative != ".";
}

// The file of a path below one of the roots. Empty, with the reason in error.
std::optional<Item> Locate(const AssetCatalogDesc& desc, std::string_view path, std::string& error)
{
    const AssetSourceRoot* root = nullptr;
    for (const AssetSourceRoot& candidate : desc.m_roots)
    {
        if (path.starts_with(candidate.m_prefix)
            && (root == nullptr || candidate.m_prefix.size() > root->m_prefix.size()))
        {
            root = &candidate;
        }
    }
    if (IsEngine(path))
    {
        error = "The content of the engine is read only.";
        return std::nullopt;
    }
    const auto relative = root == nullptr || !core::AssetPath::IsValid(path)
        ? std::nullopt
        : core::Paths::FromUtf8(path.substr(root->m_prefix.size()));
    if (!relative || relative->empty())
    {
        error = kNoFile;
        return std::nullopt;
    }
    Item item;
    item.root = root->m_directory;
    item.file = root->m_directory / *relative;
    item.path = std::string(path);
    std::error_code status;
    item.isFolder = fs::is_directory(item.file, status);
    if (!Exists(item.file) || !IsInside(item.root, item.file)
        || (!item.isFolder && !AssetImporterKinds::FromSourcePath(item.path)))
    {
        error = kNoFile;
        return std::nullopt;
    }
    return item;
}

// Without repetition, nor what is inside of another one of them.
std::optional<std::vector<Item>> LocateAll(const AssetCatalogDesc& desc, std::span<const std::string> paths,
                                           std::string& error)
{
    std::vector<std::string> sorted(paths.begin(), paths.end());
    std::ranges::sort(sorted);
    const auto repeated = std::ranges::unique(sorted);
    sorted.erase(repeated.begin(), repeated.end());
    std::vector<Item> items;
    for (const std::string& path : sorted)
    {
        const bool isInside = std::ranges::any_of(sorted, [&path](const std::string& other) {
            return other != path && IsUnder(path, other);
        });
        if (isInside)
        {
            continue;
        }
        std::optional<Item> item = Locate(desc, path, error);
        if (!item)
        {
            return std::nullopt;
        }
        items.push_back(std::move(*item));
    }
    return items;
}

// Whether directory has something with that name, ignoring the case, other than self: Linux would take both, Windows and
// macOS would not.
bool IsNameTaken(const fs::path& directory, std::string_view name, const fs::path& self)
{
    const std::string lower = Lower(std::string(name));
    std::error_code error;
    for (fs::directory_iterator it(directory, error), end; !error && it != end; it.increment(error))
    {
        std::error_code same;
        if (Lower(Utf8(it->path().filename())) == lower && !fs::equivalent(it->path(), self, same))
        {
            return true;
        }
    }
    return false;
}

class Metas
{
public:
    Metas()
    {
        assetmeta::AssetMetaTypes::Register(m_types);
        m_types.Freeze();
    }

    std::optional<std::string> MakeDefault(std::string_view path) const
    {
        const auto meta = AssetMetaFile::MakeDefault(path);
        return meta ? std::optional(AssetMetaFile::Write(m_types, *meta)) : std::nullopt;
    }

    // Of the .rmeta of the source; the default one without it. Empty if it cannot be read.
    std::optional<assetmeta::AssetMeta> Read(const fs::path& file, std::string_view path) const
    {
        const fs::path meta = MetaOf(file);
        if (!Exists(meta))
        {
            return AssetMetaFile::MakeDefault(path);
        }
        std::error_code error;
        const std::uintmax_t size = fs::file_size(meta, error);
        const auto text = error || size > kMaxTextSize ? std::nullopt : core::FileSystem::ReadText(meta);
        std::vector<std::string> errors;
        return text ? AssetMetaFile::Read(m_types, path, *text, errors) : std::nullopt;
    }

    std::string Write(const assetmeta::AssetMeta& meta) const { return AssetMetaFile::Write(m_types, meta); }

private:
    core::TypeRegistry m_types;
};

// The .mtl files that an .obj names, relative to its folder.
std::vector<fs::path> MaterialFilesOf(const fs::path& obj)
{
    std::vector<fs::path> found;
    std::error_code error;
    const std::uintmax_t size = fs::file_size(obj, error);
    if (error || size > kMaxTextSize)
    {
        return found;
    }
    const std::string text = core::FileSystem::ReadText(obj).value_or(std::string());
    std::string_view rest = text;
    while (!rest.empty())
    {
        const std::size_t end = rest.find('\n');
        std::string_view line = rest.substr(0, end);
        rest.remove_prefix(end == std::string_view::npos ? rest.size() : end + 1);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
        {
            line.remove_suffix(1);
        }
        line.remove_prefix(std::min(line.find_first_not_of(" \t"), line.size()));
        if (!line.starts_with("mtllib ") && !line.starts_with("mtllib\t"))
        {
            continue;
        }
        line.remove_prefix(line.find_first_not_of(" \t", 6));
        const auto relative = core::Paths::FromUtf8(line);
        std::error_code missing;
        if (relative && !relative->empty() && !relative->has_root_path()
            && std::ranges::find(*relative, fs::path("..")) == relative->end()
            && fs::is_regular_file(obj.parent_path() / *relative, missing))
        {
            found.push_back(relative->lexically_normal());
        }
    }
    return found;
}

bool IsObj(const fs::path& file)
{
    return Lower(Utf8(file.extension())) == ".obj";
}

// Whether an .obj that does not leave names the .mtl too.
bool IsShared(const fs::path& mtl, const std::vector<Item>& leaving)
{
    std::error_code error;
    for (fs::directory_iterator it(mtl.parent_path(), error), end; !error && it != end; it.increment(error))
    {
        const fs::path& other = it->path();
        if (!IsObj(other) || std::ranges::any_of(leaving, [&other](const Item& item) { return item.file == other; }))
        {
            continue;
        }
        for (const fs::path& named : MaterialFilesOf(other))
        {
            std::error_code same;
            if (fs::equivalent(other.parent_path() / named, mtl, same))
            {
                return true;
            }
        }
    }
    return false;
}

bool HaveSameContent(const fs::path& first, const fs::path& second)
{
    const auto a = core::FileSystem::ReadText(first);
    return a && a == core::FileSystem::ReadText(second);
}

// Writes the .rmeta of a source that has none, so that its identity goes with it.
bool KeepIdentity(AssetFileTransaction& files, const Metas& metas, const fs::path& file, std::string_view path)
{
    const auto text = Exists(MetaOf(file)) ? std::nullopt : metas.MakeDefault(path);
    return !text || files.Write(MetaOf(file), *text);
}

// A source or a folder to target, which is in an existing folder, with what goes with it. moved: the .mtl already taken.
std::string MoveItem(AssetFileTransaction& files, const Metas& metas, const Item& item, const fs::path& target,
                     const std::vector<Item>& items, std::set<fs::path>& moved)
{
    const std::string name = Utf8(target.filename());
    if (IsNameTaken(target.parent_path(), name, item.file)
        || (!item.isFolder && IsNameTaken(target.parent_path(), name + ".rmeta", MetaOf(item.file))))
    {
        return name + " already exists there.";
    }
    if (item.isFolder)
    {
        std::error_code error;
        for (fs::recursive_directory_iterator it(item.file, error), end; !error && it != end; it.increment(error))
        {
            const std::string path = item.path + "/" + Utf8(it->path().lexically_relative(item.file));
            std::error_code status;
            if (it->is_regular_file(status) && AssetImporterKinds::FromSourcePath(path)
                && !KeepIdentity(files, metas, it->path(), path))
            {
                return files.GetError();
            }
        }
        if (error)
        {
            return "The folder cannot be read.";
        }
        return files.Move(item.file, target) ? std::string() : files.GetError();
    }
    if (!KeepIdentity(files, metas, item.file, item.path))
    {
        return files.GetError();
    }
    if (IsObj(item.file) && item.file.parent_path() != target.parent_path())
    {
        for (const fs::path& relative : MaterialFilesOf(item.file))
        {
            const fs::path from = item.file.parent_path() / relative;
            const fs::path to = target.parent_path() / relative;
            if (moved.contains(from) || !IsInside(item.root, from))
            {
                continue;
            }
            if (Exists(to))
            {
                if (!HaveSameContent(from, to))
                {
                    return Utf8(relative) + " already exists there with another content.";
                }
                continue;
            }
            const bool isKept = IsShared(from, items);
            if (!files.CreateDirectories(to.parent_path()) || !(isKept ? files.Copy(from, to) : files.Move(from, to)))
            {
                return files.GetError();
            }
            moved.insert(from);
        }
    }
    return files.Move(item.file, target) && files.Move(MetaOf(item.file), MetaOf(target)) ? std::string()
                                                                                          : files.GetError();
}

// The identities that the sources of the project have.
assetmeta::AssetIdentityIndex ReadIdentities(const AssetCatalogDesc& desc, const Metas& metas)
{
    assetmeta::AssetIdentityIndex index;
    for (const AssetSourceRoot& root : desc.m_roots)
    {
        std::error_code error;
        for (fs::recursive_directory_iterator it(root.m_directory, error), end; !error && it != end; it.increment(error))
        {
            const std::string path = root.m_prefix + Utf8(it->path().lexically_relative(root.m_directory));
            const auto kind = AssetImporterKinds::FromSourcePath(path);
            std::error_code status;
            if (!kind || !it->is_regular_file(status))
            {
                continue;
            }
            const auto meta = metas.Read(it->path(), path);
            static_cast<void>(index.Add(*kind, path,
                                        meta ? meta->m_identity : assetmeta::AssetIdentity::FromSourcePath(path)));
        }
    }
    return index;
}

// The copy of a source: its file and a .rmeta with another identity. identityFolder: null, that of its path.
std::string CopySource(AssetFileTransaction& files, const Metas& metas, assetmeta::AssetIdentityIndex& identities,
                       const fs::path& from, const std::string& fromPath, const fs::path& to, const std::string& toPath,
                       bool keepsIdentityFolder)
{
    auto meta = metas.Read(from, fromPath);
    const auto kind = AssetImporterKinds::FromSourcePath(toPath);
    if (!meta || !kind)
    {
        return fromPath + ".rmeta cannot be read.";
    }
    std::string wanted = toPath;
    // The textures of a model are looked for from its identity: a copy of a moved one keeps finding them.
    if (keepsIdentityFolder && *kind == AssetImporterKind::Model)
    {
        wanted = Join(ParentOf(meta->m_identity), LastPart(toPath));
    }
    meta->m_identity = identities.MakeUnique(*kind, wanted);
    static_cast<void>(identities.Add(*kind, toPath, meta->m_identity));
    return files.Copy(from, to) && files.Write(MetaOf(to), metas.Write(*meta)) ? std::string() : files.GetError();
}

} // namespace

std::string AssetFileOperations::Move(const AssetCatalogDesc& desc, std::span<const std::string> paths,
                                      std::string_view folder)
{
    std::string error;
    const auto items = LocateAll(desc, paths, error);
    if (!items)
    {
        return error;
    }
    fs::path directory;
    fs::path root;
    if (folder.empty())
    {
        for (const AssetSourceRoot& candidate : desc.m_roots)
        {
            if (candidate.m_prefix.empty())
            {
                root = directory = candidate.m_directory;
                break;
            }
        }
    }
    else if (const auto target = Locate(desc, folder, error); target && target->isFolder)
    {
        root = target->root;
        directory = target->file;
    }
    if (directory.empty())
    {
        return "The destination is not a folder of the project.";
    }

    const Metas metas;
    AssetFileTransaction files;
    std::set<fs::path> moved;
    for (const Item& item : *items)
    {
        if (item.isFolder && IsUnder(folder, item.path))
        {
            return "A folder cannot go inside of itself.";
        }
        if (ParentOf(item.path) == folder)
        {
            continue;
        }
        const fs::path target = directory / item.file.filename();
        if (item.root != root)
        {
            return "The destination is of another source folder.";
        }
        if (std::string reason = MoveItem(files, metas, item, target, *items, moved); !reason.empty())
        {
            return reason;
        }
    }
    files.Commit();
    return {};
}

std::string AssetFileOperations::Rename(const AssetCatalogDesc& desc, std::string_view path, std::string_view name)
{
    std::string error;
    const std::optional<Item> item = Locate(desc, path, error);
    if (!item)
    {
        return error;
    }
    const std::string extension = item->isFolder ? std::string() : Utf8(item->file.extension());
    const std::string fileName = std::string(name) + extension;
    const std::string renamed = Join(ParentOf(path), fileName);
    if (name.empty() || name.front() == '.' || name.find('/') != std::string_view::npos
        || !core::AssetPath::IsValid(renamed) || IsEngine(renamed))
    {
        return "This name cannot be used.";
    }
    const auto relative = core::Paths::FromUtf8(fileName);
    if (!relative)
    {
        return "This name cannot be used.";
    }
    if (renamed == path)
    {
        return {};
    }
    const Metas metas;
    AssetFileTransaction files;
    std::set<fs::path> moved;
    if (std::string reason =
            MoveItem(files, metas, *item, item->file.parent_path() / *relative, {*item}, moved);
        !reason.empty())
    {
        return reason;
    }
    files.Commit();
    return {};
}

std::string AssetFileOperations::Duplicate(const AssetCatalogDesc& desc, std::string_view path, std::string& newPath)
{
    newPath.clear();
    std::string error;
    const std::optional<Item> item = Locate(desc, path, error);
    if (!item)
    {
        return error;
    }
    const std::string extension = item->isFolder ? std::string() : Utf8(item->file.extension());
    const std::string stem = item->isFolder ? Utf8(item->file.filename()) : Utf8(item->file.stem());
    fs::path target;
    std::string targetPath;
    for (int number = 2; target.empty(); ++number)
    {
        const std::string name = stem + " " + std::to_string(number) + extension;
        const auto relative = core::Paths::FromUtf8(name);
        targetPath = Join(ParentOf(path), name);
        if (!relative || !core::AssetPath::IsValid(targetPath))
        {
            return "The copy cannot have a name.";
        }
        const fs::path candidate = item->file.parent_path() / *relative;
        if (!IsNameTaken(item->file.parent_path(), name, {})
            && !IsNameTaken(item->file.parent_path(), name + ".rmeta", {}))
        {
            target = candidate;
        }
    }

    const Metas metas;
    assetmeta::AssetIdentityIndex identities = ReadIdentities(desc, metas);
    AssetFileTransaction files;
    if (!item->isFolder)
    {
        if (std::string reason =
                CopySource(files, metas, identities, item->file, item->path, target, targetPath, true);
            !reason.empty())
        {
            return reason;
        }
    }
    else
    {
        if (!files.CreateDirectories(target))
        {
            return files.GetError();
        }
        // Listed first: the copy is beside, but a link could make the walk find it.
        std::vector<fs::path> children;
        std::error_code walk;
        for (fs::recursive_directory_iterator it(item->file, walk), end; !walk && it != end; it.increment(walk))
        {
            children.push_back(it->path());
        }
        if (walk)
        {
            return "The folder cannot be read.";
        }
        for (const fs::path& child : children)
        {
            const fs::path relative = child.lexically_relative(item->file);
            const std::string from = item->path + "/" + Utf8(relative);
            std::error_code status;
            if (!IsInside(item->root, child))
            {
                continue;
            }
            if (fs::is_directory(child, status))
            {
                if (!files.CreateDirectories(target / relative))
                {
                    return files.GetError();
                }
            }
            else if (child.extension() == std::string(AssetMetaFile::kExtension)
                     && Exists(fs::path(child).replace_extension()))
            {
                continue; // With its source.
            }
            else if (AssetImporterKinds::FromSourcePath(from))
            {
                if (std::string reason = CopySource(files, metas, identities, child, from, target / relative,
                                                    targetPath + "/" + Utf8(relative), false);
                    !reason.empty())
                {
                    return reason;
                }
            }
            else if (!files.Copy(child, target / relative))
            {
                return files.GetError();
            }
        }
    }
    files.Commit();
    newPath = std::move(targetPath);
    return {};
}

std::string AssetFileOperations::Delete(const AssetCatalogDesc& desc, std::span<const std::string> paths,
                                        const std::filesystem::path& trash)
{
    std::string error;
    const auto items = LocateAll(desc, paths, error);
    if (!items || items->empty())
    {
        return error;
    }
    AssetFileTransaction files;
    fs::path folder;
    for (int number = 1; folder.empty(); ++number)
    {
        if (!Exists(trash / std::to_string(number)))
        {
            folder = trash / std::to_string(number);
        }
    }
    if (trash.empty() || !files.CreateDirectories(folder))
    {
        return "The trash folder cannot be created.";
    }
    std::set<fs::path> moved;
    for (const Item& item : *items)
    {
        const fs::path target = folder / item.file.lexically_relative(item.root);
        if (!files.CreateDirectories(target.parent_path()))
        {
            return files.GetError();
        }
        if (IsObj(item.file))
        {
            for (const fs::path& relative : MaterialFilesOf(item.file))
            {
                const fs::path mtl = item.file.parent_path() / relative;
                const fs::path to = target.parent_path() / relative;
                if (moved.contains(mtl) || !IsInside(item.root, mtl) || IsShared(mtl, *items))
                {
                    continue;
                }
                if (!files.CreateDirectories(to.parent_path()) || !files.Move(mtl, to))
                {
                    return files.GetError();
                }
                moved.insert(mtl);
            }
        }
        if (!files.Move(item.file, target)
            || (!item.isFolder && Exists(MetaOf(item.file)) && !files.Move(MetaOf(item.file), MetaOf(target))))
        {
            return files.GetError();
        }
    }
    files.Commit();
    return {};
}

} // namespace reality::editor
