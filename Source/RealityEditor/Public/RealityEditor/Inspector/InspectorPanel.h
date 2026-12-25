#pragma once

#include <RealityEditor/Inspector/AddComponentMenu.h>

#include <string>

namespace reality::editorui
{
class DialogManager;
}

namespace reality::engine
{
class LayerRegistry;
class TagNames;
}

namespace reality::editor
{

class AssetInspector;
class AssetPicker;
class InspectorRegistry;
class SceneEditState;

// The inspector of the selection, with the layout of the previous editor (EditorLayer.cpp, DrawInspectorPanel):
// - Without selection, the text that explains it. With several entities, the "Multi-Edit" badge and their list.
// - A header that does not scroll: icon, name, "Add Component" and the search.
// - "Transform", and a section for each component that all the selected entities have, in the order of their DisplayName. If
//   some component is only in some of them, a line says so.
// - The components of types that are not registered (engine::UnknownDataComponent), by name and read only.
//
// Everything edits the whole selection in one step of undo. Removing a component asks first.
//
// Ownership: the application, which adds it to PanelHost as "inspector". Everything given must outlive it.
// Threads: the Game Thread.
class InspectorPanel
{
public:
    InspectorPanel(SceneEditState& state, const InspectorRegistry& registry, editorui::DialogManager& dialogs,
                   const engine::LayerRegistry* layers, engine::TagNames* tags) noexcept;

    InspectorPanel(const InspectorPanel&) = delete;
    InspectorPanel& operator=(const InspectorPanel&) = delete;

    void SetAssetPicker(AssetPicker* assets) noexcept { m_assets = assets; } // It must outlive the panel.

    // While it is active, the window shows it instead of the selection of the scene. It must outlive the panel.
    void SetAssetInspector(AssetInspector* inspector) noexcept { m_assetInspector = inspector; }

    // The content of its window.
    void Draw();

private:
    void DrawHeader();
    void DrawComponents();

    SceneEditState& m_state;
    const InspectorRegistry& m_registry;
    editorui::DialogManager& m_dialogs;
    const engine::LayerRegistry* m_layers;
    engine::TagNames* m_tags;
    AssetPicker* m_assets = nullptr;
    AssetInspector* m_assetInspector = nullptr;
    AddComponentMenu m_addMenu;
    std::string m_search;
    std::string m_name; // While it is typed.
};

} // namespace reality::editor
