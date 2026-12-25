#pragma once

#include <RealityEditor/Hierarchy/HierarchyModel.h>
#include <RealityEngine/Serialization/SceneEntityId.h>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace reality::core
{
struct AssetId;
}

namespace reality::editorui
{
class CommandRegistry;
}

namespace reality::editor
{

class SceneEditState;

// The "Scene Explorer", with the layout of the previous editor (EditorLayer.cpp, DrawHierarchyPanel and DrawEntityNode):
// search, buttons to create, delete and duplicate, the node of the scene, the tree with icon, eye and type, and the count at
// the bottom. It replaces SceneListPanel.
//
// - Click selects, Ctrl adds or takes out, Shift selects up to there; double click focuses the camera.
// - Dragging moves the whole selection, if it was dragged: over a row, inside of it; between two, as sibling, which the
//   previous editor did not have; over the node of the scene, without parent.
// - The menu of a row and the buttons are commands: "edit.rename", "edit.duplicate", "edit.delete", "view.focus" and
//   "create.*", which act on the selection.
//
// Only the visible rows are drawn, with ImGuiListClipper. The changes are made after drawing the list.
//
// Ownership: the application, which adds it as "scene.explorer". Everything given must outlive it.
// Threads: the Game Thread.
class HierarchyPanel
{
public:
    static constexpr const char* kDragPayload = "REALITY_ENTITIES"; // Without data: it is the selection.

    HierarchyPanel(SceneEditState& state, editorui::CommandRegistry& commands) noexcept;

    HierarchyPanel(const HierarchyPanel&) = delete;
    HierarchyPanel& operator=(const HierarchyPanel&) = delete;

    // The content of its window. sceneName: of the node of the scene.
    void Draw(std::string_view sceneName);

    // A mesh dragged from the browser onto the panel is added to the scene with it.
    void SetMeshDrop(std::function<void(core::AssetId)> handler) { m_meshDrop = std::move(handler); }

private:
    void DropAsset(); // Over the last item.

    std::function<void(core::AssetId)> m_meshDrop{};
    SceneEditState& m_state;
    editorui::CommandRegistry& m_commands;
    HierarchyModel m_model;
    std::string m_search;
    engine::SceneEntityId m_anchor; // Of the selection with Shift.
    std::uint64_t m_selectionRevision = 0; // To reveal what was selected in another place.
};

} // namespace reality::editor
