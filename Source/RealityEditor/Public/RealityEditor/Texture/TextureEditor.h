#pragma once

#include <RealityCore/Assets/AssetHandle.h>
#include <RealityCore/Assets/TextureView.h>
#include <RealityCore/Math/Glm.h>
#include <RealityEditor/Assets/AssetSettingsView.h>
#include <RealityEditor/Documents/IAssetDocument.h>
#include <RealityEditor/Texture/TextureFacts.h>
#include <RealityEditor/Viewport/ViewportSize.h>
#include <RealityRenderer/Preview/TexturePreviewChannel.h>

#include <cstdint>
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

// The tab of a texture: the cooked image, with its mip, channel, exposure, tiling, zoom (the wheel, to the mouse) and pan;
// and in the inspector what was cooked and the settings of its .rmeta. An image that is cooked for several uses (_linear,
// _normal) has a list to choose which one is seen.
//
// The settings change the image after Save, which cooks: it is the only way to see the compression as it will be.
//
// Ownership: AssetDocumentHost. The context must outlive it. Threads: the Game Thread.
class TextureEditor final : public IAssetDocument
{
public:
    // The Factory of AssetDocumentHost for core::AssetType::Texture. One without a source, such as those inside of a model,
    // opens too, only to be seen, and says where it comes from.
    static std::unique_ptr<IAssetDocument> Open(AssetDocumentContext& context, const AssetCatalogEntry& entry,
                                                std::vector<std::string>& errors);
    ~TextureEditor() override;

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
    TextureEditor(AssetDocumentContext& context, const AssetCatalogEntry& entry,
                  std::unique_ptr<AssetMetaDocument> settings);

    AssetDocumentContext& m_context;
    core::AssetId m_asset;
    std::string m_name;
    std::unique_ptr<AssetMetaDocument> m_settings; // Null: without source.
    AssetSettingsView m_settingsView;

    std::vector<core::AssetId> m_variants; // Of the same source, that are cooked.
    core::AssetId m_shown; // One of them.
    core::AssetHandle<core::TextureView> m_loading; // Until m_facts are read.
    std::optional<TextureFacts> m_facts;

    ViewportSize m_size;
    renderer::ImGuiTextureId m_image;
    renderer::TexturePreviewChannel m_channel = renderer::TexturePreviewChannel::Rgb;
    std::uint32_t m_mip = 0;
    float m_exposureStops = 0.0f;
    float m_zoom = 1.0f; // Pixels per texel of mip 0.
    glm::vec2 m_pan{0.0f}; // Pixels, from the center.
    bool m_isFitWanted = true;
    bool m_isTiled = false;
    bool m_isLinearFiltered = false;
};

} // namespace reality::editor
