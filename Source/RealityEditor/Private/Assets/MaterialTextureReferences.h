#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/AssetType.h>
#include <RealityCore/Material/MaterialTextureUsage.h>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace reality::editor
{

class AssetCatalog;
struct AssetCatalogEntry;

// How the editor names the textures and materials of a material source, as the cooker does. Shared by the documents of
// materials and of material graphs.
//
// Stateless. Threads: the Game Thread. FindId may read a cooked texture from the disk, once per path.
class MaterialTextureReferences
{
public:
    MaterialTextureReferences() = delete;

    // By its identity path, or by the current place of its source.
    static const AssetCatalogEntry* FindEntry(const AssetCatalog& catalog, core::AssetType type, std::string_view path,
                                              std::string_view extension);

    // The id that the cooker writes for a use of a texture. srgb: what is known of the cooked files, to not read twice.
    static std::optional<core::AssetId> FindId(const AssetCatalog& catalog, std::string_view path,
                                               core::MaterialTextureUsage usage, std::map<std::string, bool>& srgb);

    // The path that a source writes for an asset. resolved: the paths already known. Empty: it cannot be named.
    static std::string FindPath(const AssetCatalog& catalog, const std::map<std::uint64_t, std::string>& resolved,
                                core::AssetId id);
};

} // namespace reality::editor
