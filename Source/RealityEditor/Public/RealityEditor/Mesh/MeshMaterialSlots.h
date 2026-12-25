#pragma once

#include <RealityAssetMeta/ModelImportSettings.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityEditor/Mesh/MeshFacts.h>

#include <cstddef>
#include <optional>

namespace reality::editor
{

class AssetCatalog;
class AssetMetaDocument;
struct AssetCatalogEntry;

// Joins the slots of a cooked mesh with those of the .rmeta of its model, which are keyed by the name of the material in
// the model: the n-th slot of the mesh with a name is the n-th of the .rmeta with it.
//
// Threads: the Game Thread.
class MeshMaterialSlots
{
public:
    // Of the settings of a mesh document. nullptr if they are not those of a model.
    static const assetmeta::ModelImportSettings* GetImport(const AssetMetaDocument& document) noexcept;

    // Index in settings.m_materials of the slot of the mesh. Empty: the .rmeta does not have it.
    static std::optional<std::size_t> Find(const assetmeta::ModelImportSettings& settings, const MeshFacts& facts,
                                           std::size_t slot);

    // What the .rmeta says of the slot. Zero: the default material.
    static core::AssetId GetMaterial(const assetmeta::ModelImportSettings& settings, const MeshFacts& facts,
                                     std::size_t slot, const AssetCatalog& catalog);

    // With external materials: writes the material of the slot, or the default one with nullptr, as one step of undo of
    // the document. false if nothing could be written.
    static bool Assign(AssetMetaDocument& document, const MeshFacts& facts, std::size_t slot,
                       const AssetCatalogEntry* material);
};

} // namespace reality::editor
