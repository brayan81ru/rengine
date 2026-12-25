#pragma once

#include <RealityCore/Formats/AssetType.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Assets/AssetSettingsView.h>
#include <RealityEditor/Documents/IAssetDocument.h>
#include <RealityEditor/Preview/PreviewStage.h>
#include <RealityEditor/Preview/PreviewViewport.h>

#include <memory>
#include <string>
#include <vector>

namespace reality::editor
{

class AssetMetaDocument;
struct AssetCatalogEntry;
struct AssetDocumentContext;

// The tab of a material or of a mesh while its type has no editor of its own: the asset in its PreviewStage, and in the
// inspector the import and cooking settings of its source. MaterialEditor (Ticket E.19e) and MeshEditor (E.19f) take its
// place in AssetDocumentHost::Register.
//
// Ownership: AssetDocumentHost. The context must outlive it. Threads: the Game Thread.
class AssetPreviewDocument final : public IAssetDocument
{
public:
    // The Factory of AssetDocumentHost for core::AssetType::Material and Mesh. The asset must be cooked.
    static std::unique_ptr<IAssetDocument> Open(AssetDocumentContext& context, const AssetCatalogEntry& entry,
                                                std::vector<std::string>& errors);
    ~AssetPreviewDocument() override;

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
    AssetPreviewDocument(AssetDocumentContext& context, const AssetCatalogEntry& entry);

    void LoadSettings(std::vector<std::string>& errors); // Null m_settings without a source of its own.

    AssetDocumentContext& m_context;
    core::AssetId m_asset;
    core::AssetType m_type;
    std::string m_name;
    core::TypeRegistry m_types; // Before the document of the settings, which uses it.
    std::unique_ptr<AssetMetaDocument> m_settings;
    AssetSettingsView m_settingsView;
    PreviewStage m_stage;
    PreviewViewport m_viewport;
    bool m_hasBounds = false; // Of a mesh: m_stage has its real ones.
    bool m_isFramed = false;
};

} // namespace reality::editor
