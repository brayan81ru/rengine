#pragma once

#include <cstdint>

namespace reality::assetmeta
{

// What converts a source file into cooked assets, which decides the settings that it has. Files store its name
// (AssetImporterKinds), never the number. Audio, animation, data tables and the rest are appended by the ticket that
// implements their cooking, with their settings.
enum class AssetImporterKind : std::uint8_t
{
    Model, // .glb, .obj. ModelImportSettings and ModelCookSettings.
    Texture, // Images. TextureCookSettings.
    Font, // .ttf, .otf. FontCookSettings.
    Material, // .rmaterial, .rmatinst, .rmatgraph. Only identity: the file already is its settings.
    Scene, // .rscene. Only identity.
    Prefab, // .rprefab. Only identity.
};

} // namespace reality::assetmeta
