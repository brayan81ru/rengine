#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityCore/NodeGraph/NodeId.h>
#include <RealityEditor/NodeGraph/GraphGeometry.h>
#include <RealityEditor/NodeGraph/GraphMinimap.h>
#include <RealityEditor/NodeGraph/GraphNodeNote.h>
#include <RealityEditor/NodeGraph/GraphSelection.h>
#include <RealityEditor/NodeGraph/GraphViewTransform.h>
#include <RealityEditor/NodeGraph/NodeAddMenu.h>
#include <RealityEditor/NodeGraph/NodeGraphInteraction.h>
#include <RealityEditor/Viewport/ViewportLayout.h>
#include <RealityEditor/Properties/PropertyValue.h>

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace reality::editor
{

class INodeGraphDocument;
class NodePropertySource;
struct GraphFragment;
struct InspectorContext;

// The canvas where a graph is seen and edited, with its bar: frame, arrange, group, focus. It serves any graph: material now;
// scripts, particles and state machines later. As NodeGraphEditor of the previous editor of the author (C) Brayan Rivas.
//
// Nodes out of the view are not drawn. Under a zoom of 0.72 a node has no fields nor small text. The active node has fields
// for its values, with the drawers of the inspector; the others show a summary.
//
// The keys, only with the focus: Home frames all, F the selection, Tab opens the menu, Delete, Ctrl+C, X, V, D, A and G.
// Ctrl+Z and Ctrl+Y are of the application, which sends them to the document.
//
// Ownership: the editor of the asset, one for each. Everything given must outlive it.
// Threads: the Game Thread, during a frame of Dear ImGui.
class NodeGraphCanvas
{
public:
    // clipboard: of the application, so that nodes go from one tab to another.
    NodeGraphCanvas(INodeGraphDocument& document, NodePropertySource& properties, GraphFragment& clipboard);

    NodeGraphCanvas(const NodeGraphCanvas&) = delete;
    NodeGraphCanvas& operator=(const NodeGraphCanvas&) = delete;

    struct Frame
    {
        ViewportLayout::Rect area{}; // Screen of Dear ImGui.
        std::span<const GraphNodeNote> notes{};
        const InspectorContext* inspector = nullptr; // Not null: for the fields of the nodes.
        bool isInputBlocked = false; // A dialog is open.
        float coveredWidth = 0.0f; // Of the left of area, under something of the owner: framing stays out of it.
    };

    void Draw(const Frame& frame);

    const GraphSelection& GetSelection() const noexcept { return m_selection; }

    // Selects it and brings it to the view: for an error of a list, or a line of the code.
    void Reveal(core::NodeId node);
    void FrameAll() noexcept { m_isFrameAllWanted = true; } // In the next Draw.

    // Called with the position of the canvas while something is dragged over it: it uses AssetDrag to accept or to refuse, so
    // the canvas knows nothing of assets. Empty: nothing can be dropped.
    void SetDropTarget(std::function<void(const glm::vec2& position)> target) { m_dropTarget = std::move(target); }

    // Called inside of the menu of one node, to add the items of the owner, such as turning a constant into a parameter.
    void SetNodeMenu(std::function<void(core::NodeId node)> menu) { m_nodeMenu = std::move(menu); }
    void Select(core::NodeId node) { m_selection.SetNodes({node}); }

    // The canvas takes the place of the whole tab, without the preview and the details. The owner of the tab obeys it.
    bool IsFocusMode() const noexcept { return m_isFocusMode; }

    void Cancel(); // The tab is no longer drawn: closes what was being dragged.

private:
    // A curve or a gradient of a node that is not the active one: read again only when it changes.
    struct Preview
    {
        core::NodeId m_node{};
        std::uint32_t m_property = 0;
        std::vector<std::uint8_t> m_archive{};
        PropertyValue m_value{};
    };

    void DrawFields(const Frame& frame, core::NodeId node, const GraphRect& area);
    void DrawPreviews(core::NodeId active);
    void DrawContextMenu();
    void RemoveSelection();
    void CopySelection();
    void DuplicateSelection();

    INodeGraphDocument& m_document;
    NodePropertySource& m_properties;
    GraphFragment& m_clipboard;
    GraphViewTransform m_view;
    GraphGeometry m_geometry;
    GraphSelection m_selection;
    NodeGraphInteraction m_interaction;
    NodeAddMenu m_addMenu;
    GraphMinimap m_minimap;
    NodeGraphInteraction::MenuRequest m_menu; // The one that is open.
    std::function<void(const glm::vec2&)> m_dropTarget;
    std::function<void(core::NodeId)> m_nodeMenu;
    std::string m_annotationText; // The name of a group or the text of a comment while its menu edits it.
    std::uint32_t m_textId = 0; // Of that group or comment. Zero: none.
    std::vector<Preview> m_previews;
    std::string m_status;
    float m_statusSeconds = 0.0f;
    core::NodeId m_reveal{};
    bool m_isFrameAllWanted = true; // The first time.
    bool m_isFocusMode = false;
};

} // namespace reality::editor
