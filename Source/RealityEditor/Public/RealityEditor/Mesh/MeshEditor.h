#pragma once

#include <RealityAssetMeta/ModelImportSettings.h>
#include <RealityCore/Assets/AssetHandle.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Assets/AssetSettingsView.h>
#include <RealityEditor/Documents/IAssetDocument.h>
#include <RealityEditor/Mesh/MeshFacts.h>
#include <RealityEditor/Preview/PreviewStage.h>
#include <RealityEditor/Preview/PreviewViewport.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reality::editor
{

class AssetMetaDocument;
struct AssetCatalogEntry;
struct AssetDocumentContext;

// The tab of a model: the mesh in its stage, with a level of detail forced or the automatic one, and the views of
// r.Debug.View; and in the inspector what was cooked, a row for each material slot and the settings of its .rmeta (LODs and
// meshlets).
//
// Slots: with ModelMaterialMode::External, each one has the field of an asset; what is chosen is seen at once
// (PreviewStage::SetMeshMaterial) and written to ModelImportSettings::m_materials, as a single value with one step of undo.
// With Embedded they are read only, with a button that extracts the materials of the model (AssetCooker --import) and leaves
// them External.
//
// Ownership: AssetDocumentHost. The context must outlive it. Threads: the Game Thread.
class MeshEditor final : public IAssetDocument
{
public:
    // The Factory of AssetDocumentHost for core::AssetType::Mesh.
    static std::unique_ptr<IAssetDocument> Open(AssetDocumentContext& context, const AssetCatalogEntry& entry,
                                                std::vector<std::string>& errors);
    ~MeshEditor() override;

    core::AssetId GetAsset() const noexcept override { return m_asset; }
    void Draw(const AssetDocumentArea& area) override;
    void DrawDetails() override;
    PreviewFrame GetPreviewFrame() const override;
    void OnAssetsChanged() override;

    std::string_view GetSettingsName() const noexcept override { return m_name; }
    bool HasUnappliedChanges() const override;
    bool ApplyChanges() override;
    void DiscardChanges() override;
    void Undo() override;
    void Redo() override;
    void EndFrame() override;

private:
    MeshEditor(AssetDocumentContext& context, const AssetCatalogEntry& entry);

    void LoadSettings(std::vector<std::string>& errors); // Null m_settings without a source of its own.
    void ReadLoaded();
    void SyncMaterials(); // Gives the preview the materials that are chosen.
    void DrawFacts();
    void DrawSlots();

    AssetDocumentContext& m_context;
    core::AssetId m_asset;
    std::string m_name;
    core::TypeRegistry m_types; // Before the document of the settings, which uses it.
    std::unique_ptr<AssetMetaDocument> m_settings; // Null: without source.
    AssetSettingsView m_settingsView;
    core::AssetHandle<core::MeshView> m_loading; // Until m_facts are read.
    std::optional<MeshFacts> m_facts;
    assetmeta::ModelImportSettings m_shown{}; // Those of the materials that the preview has.
    PreviewStage m_stage;
    PreviewViewport m_viewport;
    bool m_isShownStale = true;
    bool m_isFramed = false;
};

} // namespace reality::editor
