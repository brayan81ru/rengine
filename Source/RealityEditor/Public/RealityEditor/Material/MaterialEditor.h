#pragma once

#include <RealityEditor/Documents/IAssetDocument.h>
#include <RealityEditor/Preview/PreviewStage.h>
#include <RealityEditor/Preview/PreviewViewport.h>

#include <memory>
#include <string>
#include <vector>

namespace reality::assetmeta
{
class MaterialNodeLibrary;
}

namespace reality::editor
{

class MaterialDocument;
class MaterialLivePreview;
struct AssetCatalogEntry;
struct AssetDocumentContext;

// The tab of a material or of an instance: the preview in the center and, in the inspector, its shader or parent, its blend
// mode, and a group for each PropertyMetadata::kCategory of the shader, each texture next to its factor. The rows of an
// instance have the check box of IPropertyOverrides. The errors of the material are shown over the preview.
//
// It knows no shader by name: what it shows comes from core::MaterialShaderRegistry, also for those that a game registers
// and, later, for those that a graph generates (Ticket E.21).
//
// Ownership: AssetDocumentHost. The context must outlive it. Threads: the Game Thread.
class MaterialEditor final : public IAssetDocument
{
public:
    // The Factory of AssetDocumentHost for core::AssetType::Material.
    static std::unique_ptr<IAssetDocument> Open(AssetDocumentContext& context, const AssetCatalogEntry& entry,
                                                std::vector<std::string>& errors,
                                                const assetmeta::MaterialNodeLibrary* nodes = nullptr);
    ~MaterialEditor() override;

    core::AssetId GetAsset() const noexcept override { return m_asset; }
    void Draw(const AssetDocumentArea& area) override;
    void DrawDetails() override;
    PreviewFrame GetPreviewFrame() const override;
    void OnAssetsChanged() override;
    bool HasDrafts() const noexcept override;

    std::string_view GetSettingsName() const noexcept override { return m_name; }
    bool HasUnappliedChanges() const override;
    bool ApplyChanges() override;
    void DiscardChanges() override;
    void Undo() override;
    void Redo() override;
    void EndFrame() override;

private:
    MaterialEditor(AssetDocumentContext& context, const AssetCatalogEntry& entry,
                   std::unique_ptr<MaterialDocument> document);

    void Sync(); // Gives the preview what has to be drawn.
    bool IsCooked(); // The cooked file is as the material.

    AssetDocumentContext& m_context;
    core::AssetId m_asset;
    std::string m_name;
    std::string m_search;
    std::unique_ptr<MaterialDocument> m_document;
    std::unique_ptr<MaterialLivePreview> m_live;
    PreviewStage m_stage;
    PreviewViewport m_viewport;
    bool m_isWaitingForCook = false; // Saved: the draft stays until the cooked one arrives.
};

} // namespace reality::editor
