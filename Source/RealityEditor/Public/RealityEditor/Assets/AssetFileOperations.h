#pragma once

#include <RealityEditor/Assets/AssetCatalogDesc.h>

#include <filesystem>
#include <span>
#include <string>
#include <string_view>

namespace reality::editor
{

// Moves, renames, duplicates and deletes sources and folders of the project (Ticket E.26f). A source always goes with its
// .rmeta, which is created first if it has none, so that its identity, and with it every reference, stays. The .mtl of an .obj
// goes with it.
//
// Paths are those of AssetCatalogEntry::m_path and m_folder: of the root of the sources, with '/'. Something that has no file
// of its own, such as a material inside of a model, cannot be used here.
//
// Every function returns the reason why it could not, for the user; empty on success. All or nothing: the destinations are
// checked before anything is touched, and if something fails halfway what was done is undone. It never replaces a file.
//
// Afterwards: AssetCatalog::Refresh. Nothing has to be cooked again after moving. There is no undo.
//
// Stateless. Threads: the Game Thread; it blocks on the disk.
class AssetFileOperations
{
public:
    AssetFileOperations() = delete;

    // A folder cannot go inside of itself.
    static std::string Move(const AssetCatalogDesc& desc, std::span<const std::string> paths, std::string_view folder);

    static std::string Rename(const AssetCatalogDesc& desc, std::string_view path, std::string_view name); // No extension.

    // Next to it, "Crate 2.glb", with the same settings and a new identity: those that use the original do not change.
    static std::string Duplicate(const AssetCatalogDesc& desc, std::string_view path, std::string& newPath);

    // They are not erased: they go to a new folder of trash (Library/Editor/Trash), where the user can take them back. The
    // question, with AssetUsers, comes before.
    static std::string Delete(const AssetCatalogDesc& desc, std::span<const std::string> paths,
                              const std::filesystem::path& trash);
};

} // namespace reality::editor
