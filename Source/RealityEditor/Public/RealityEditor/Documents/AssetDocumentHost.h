#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/AssetType.h>
#include <RealityEditor/Viewport/ViewportLayout.h>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reality::editorui
{
class PanelHost;
}

namespace reality::editor
{

class IAssetDocument;
struct AssetCatalogEntry;
struct AssetDocumentContext;

// The tabs of the central area, as in the previous editor: the scene first, which does not close, and the open assets. While
// an asset is active it takes the place of the scene and of its toolbar. Its details are beside its preview, inside of the
// tab, so the inspector stays that of the scene; the scene keeps its camera, its selection and its undo.
//
// CVar sys.Editor.Documents.DetailsWidth: of the details, before the scale of the theme; dragged with the splitter. The
// application keeps it between runs (ProjectUserState). Each document has a scroll of its own.
//
// Only one of them is drawn in a frame, so previews cost nothing to the scene and need neither a second renderer nor a
// second copy of the assets. Several at once are of Ticket E.22.
//
//   documents.DrawTabs(rect, {.title = session.GetName(), .isModified = document.IsModified()});
//   if (IAssetDocument* active = documents.GetActive()) { documents.Draw(panels, seconds, isBlocked); }
//   else { viewport.Draw(...); }
//
// Ownership: the application. The context must outlive it.
// Threads: the Game Thread, during a frame of Dear ImGui, except where it says so.
class AssetDocumentHost
{
public:
    // nullptr, with the reasons in errors, if the asset cannot be opened.
    using Factory = std::function<std::unique_ptr<IAssetDocument>(const AssetCatalogEntry& entry,
                                                                  std::vector<std::string>& errors)>;

    struct SceneTab
    {
        std::string_view title{};
        bool isModified = false;
    };

    static constexpr float kTabHeight = 28.0f; // Of the row of tabs, before the scale of the theme.

    explicit AssetDocumentHost(AssetDocumentContext& context);
    ~AssetDocumentHost();

    AssetDocumentHost(const AssetDocumentHost&) = delete;
    AssetDocumentHost& operator=(const AssetDocumentHost&) = delete;

    void Register(core::AssetType type, Factory factory); // One for each type (asserted).
    bool CanOpen(core::AssetType type) const { return m_factories.contains(type); }

    // Brings its tab to the front, opening it if it is not there. false, after telling the user why, if it cannot.
    bool Open(const AssetCatalogEntry& entry);

    // Asks first if something is not saved: Save, Discard or Cancel. An asset that is not open: nothing.
    void Close(core::AssetId asset);
    void CloseWithoutAsking(core::AssetId asset); // Its source has been deleted.

    void ShowScene();
    IAssetDocument* GetActive() const noexcept; // Null: the scene.

    void DrawTabs(const ViewportLayout::Rect& rect, const SceneTab& scene);

    // The window of the active document, with its actions: Save, Revert, Undo, Redo and Show in Browser; then its preview
    // (IAssetDocument::Draw) and, at its right, its details (IAssetDocument::DrawDetails). One must be active (asserted).
    void Draw(const editorui::PanelHost& panels, float seconds, bool isInputBlocked);

    // In the order of the tabs, for the question before closing the editor. Valid until one opens or closes.
    std::span<const std::unique_ptr<IAssetDocument>> GetDocuments() const noexcept { return m_documents; }

    void OnAssetsChanged(); // To all of them, see IAssetDocument.
    void EndFrame(); // To all of them, after everything has been drawn. What was closed in the frame is destroyed here.

private:
    IAssetDocument* Find(core::AssetId asset) const noexcept;
    void Remove(core::AssetId asset);

    AssetDocumentContext& m_context;
    std::map<core::AssetType, Factory> m_factories;
    std::vector<std::unique_ptr<IAssetDocument>> m_documents;
    std::vector<std::unique_ptr<IAssetDocument>> m_closed; // Until EndFrame.
    core::AssetId m_active{}; // Zero: the scene.
    bool m_isFocusWanted = false; // The window of another document takes the keyboard.
};

} // namespace reality::editor
