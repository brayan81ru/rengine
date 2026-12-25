#pragma once

#include <string>
#include <string_view>
#include <utility>

namespace reality::editor
{

class AssetMetaDocument;
class AssetPicker;
class InspectorRegistry;

// The settings of an AssetMetaDocument: search, a tab for all targets, for each platform and for each profile, the rows with
// their check box and the layer that each value comes from. What AssetInspector draws, taken out of it so that the editors of
// textures and meshes show the same (Ticket E.19d).
//
// It neither applies nor reverts: that is of its owner.
//
// Ownership: whoever draws it. The registry and the picker must outlive it. Threads: the Game Thread.
class AssetSettingsView
{
public:
    AssetSettingsView(const InspectorRegistry& registry, AssetPicker* picker) noexcept
        : m_registry(registry)
        , m_picker(picker)
    {
    }

    // Leaves out the settings of m_hidden: an editor that shows them in a better way draws them by itself.
    void Draw(AssetMetaDocument& document);

    // The tab to show next, as a PropertyAddress::m_component: "Platform/macos". Empty: the one that there is.
    void SetLayer(std::string layer) { m_wantedLayer = std::move(layer); }

    // A PropertyPath of the import settings, such as "Materials", or "Import" for the whole of them.
    void Hide(std::string_view path) { m_hidden = path; }

    // As tall as its rows, inside of something else that scrolls, instead of filling what is left with a scroll of its own.
    void SetAutoHeight() noexcept { m_isAutoHeight = true; }

private:
    const InspectorRegistry& m_registry;
    AssetPicker* m_picker; // May be null.
    std::string m_search;
    std::string m_wantedLayer;
    std::string m_hidden;
    bool m_isAutoHeight = false;
};

} // namespace reality::editor
