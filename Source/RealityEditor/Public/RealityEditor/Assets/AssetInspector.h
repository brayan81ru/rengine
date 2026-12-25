#pragma once

#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Assets/AssetMetaDocument.h>
#include <RealityEditor/Assets/AssetSettingsView.h>
#include <RealityEditor/Documents/ISettingsEditor.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace reality::editorui
{
class ToastManager;
}

namespace reality::editor
{

class AssetBrowserPanel;
class AssetCatalog;
class InspectorRegistry;
class Selection;

// The inspector of the assets selected in the browser: their import settings, and their cooking settings with a tab for
// all targets, for each platform and for each profile of the project (AssetMetaDocument).
//
// It takes the place of the inspector of the scene while something is selected in the browser and no entity is: with an
// entity, the browser selection is what its asset fields can be given (AssetPicker). Settings that were not applied are never thrown away: they stay, also with another selection, until Apply or
// Revert.
//
// Ownership: the application. Everything given must outlive it. Threads: the Game Thread.
class AssetInspector final : public ISettingsEditor
{
public:
    AssetInspector(const AssetCatalog& catalog, const AssetBrowserPanel& browser, const InspectorRegistry& registry,
                   editorui::ToastManager& toasts);

    // Once per frame, before drawing: follows the two selections.
    void Update(const Selection& scene);
    void EndFrame() override; // After everything has been drawn: PropertyEditSession::EndFrame.

    bool IsActive() const noexcept { return m_isActive; }
    void Draw(); // The content of the window of the inspector.

    std::string_view GetSettingsName() const noexcept override { return "asset settings"; }
    bool HasUnappliedChanges() const override;
    bool ApplyChanges() override; // As the button Apply. false if something could not be written.
    void DiscardChanges() override; // As the button Revert.

    // Assets.rcook has been written: it is read again, once there is nothing unapplied.
    void ReloadPolicy() noexcept { m_isStale = true; }

    // Called after settings have been written, so that they are cooked.
    void SetOnApplied(std::function<void()> onApplied) { m_onApplied = std::move(onApplied); }

    void Undo() override;
    void Redo() override;

    // The tab to show next, as a PropertyAddress::m_component: "Platform/macos". Empty: the one that there is.
    void SetLayer(std::string layer) { m_view.SetLayer(std::move(layer)); }

private:
    void Load(); // The document of the selection of the browser, or why there is none.
    void DrawActions();

    const AssetCatalog& m_catalog;
    const AssetBrowserPanel& m_browser;
    AssetSettingsView m_view;
    editorui::ToastManager& m_toasts;
    core::TypeRegistry m_types; // Before the document, which uses it.
    std::unique_ptr<AssetMetaDocument> m_document;
    std::function<void()> m_onApplied{};
    std::string m_message; // Why there is no document.
    std::uint64_t m_browserRevision = 0;
    std::uint64_t m_generation = 0; // Of the catalog.
    bool m_isStale = false; // The document is not the one of the selection.
    bool m_isSelectionPending = false; // Another selection waits for Apply or Revert.
    bool m_hasAssets = false; // Selected in the browser.
    bool m_isActive = false;
};

} // namespace reality::editor
