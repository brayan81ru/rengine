#include <RealityEditor/NodeGraph/NodeGraphCanvas.h>

#include "NodeGraphPainter.h"

#include <RealityCore/NodeGraph/AnnotatedGraph.h>
#include <RealityCore/NodeGraph/NodeMetadata.h>
#include <RealityCore/NodeGraph/NodeType.h>
#include <RealityEditor/NodeGraph/GraphCanvasInput.h>
#include <RealityEditor/NodeGraph/GraphFragment.h>
#include <RealityEditor/NodeGraph/INodeGraphDocument.h>
#include <RealityEditor/NodeGraph/NodeGraphOperations.h>
#include <RealityEditor/NodeGraph/NodePropertySource.h>
#include <RealityEditor/NodeGraph/NodeSearch.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Widgets/Button.h>

#include <imgui.h>

#include <algorithm>
#include <variant>
#include <vector>

namespace reality::editor
{
namespace
{

constexpr const char* kContextPopup = "##GraphContext";
constexpr float kStatusSeconds = 4.0f;

const char* NameOf(const core::NodeType& type, std::string_view key) noexcept
{
    const auto found = type.m_metadata.find(key);
    const std::string* const text = found == type.m_metadata.end() ? nullptr : std::get_if<std::string>(&found->second);
    return text != nullptr ? text->c_str() : type.m_name.c_str();
}

std::vector<core::NodeId> Selected(const GraphSelection& selection)
{
    return {selection.GetNodes().begin(), selection.GetNodes().end()};
}

} // namespace

NodeGraphCanvas::NodeGraphCanvas(INodeGraphDocument& document, NodePropertySource& properties,
                                 GraphFragment& clipboard)
    : m_document(document)
    , m_properties(properties)
    , m_clipboard(clipboard)
{
    static_cast<void>(m_properties); // For the fields on the nodes (Ticket E.20b).
}

void NodeGraphCanvas::Reveal(core::NodeId node)
{
    if (m_document.GetContent().m_graph.FindNode(node) != nullptr)
    {
        m_selection.SetNodes({node});
        m_reveal = node;
    }
}

void NodeGraphCanvas::Cancel()
{
    m_interaction.Cancel(m_document);
}

void NodeGraphCanvas::Draw(const Frame& frame)
{
    const editorui::EditorTheme& theme = editorui::EditorTheme::Get();
    const float scale = theme.GetScale();
    const float margin = ImGui::GetStyle().ItemSpacing.x;
    const float bar = ImGui::GetFrameHeight() + margin;
    m_selection.Prune(m_document.GetContent());

    // The bar.
    ImGui::SetCursorScreenPos(ImVec2(frame.area.position.x + margin, frame.area.position.y + margin * 0.5f));
    if (editorui::Button("Frame All"))
    {
        m_isFrameAllWanted = true;
    }
    ImGui::SameLine();
    const bool wantsAdd = editorui::Button("Add Node");
    ImGui::SameLine();
    ImGui::BeginDisabled(m_selection.GetNodes().empty());
    if (editorui::Button("Group"))
    {
        static_cast<void>(NodeGraphOperations::Group(m_document, "Group", Selected(m_selection)));
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (m_statusSeconds > 0.0f)
    {
        m_statusSeconds -= ImGui::GetIO().DeltaTime;
        ImGui::TextColored(theme.GetPalette().warning, "%s", m_status.c_str());
    }
    else
    {
        ImGui::TextDisabled("Tab or double click: add node. Middle button: pan. Wheel: zoom.");
    }

    const ImVec2 position(frame.area.position.x, frame.area.position.y + bar);
    const ImVec2 size(std::max(frame.area.size.x, 1.0f), std::max(frame.area.size.y - bar, 1.0f));
    ImGui::SetCursorScreenPos(position);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    const bool isVisible =
        ImGui::BeginChild("##GraphCanvas", size, ImGuiChildFlags_None,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNav);
    ImGui::PopStyleVar();
    if (!isVisible)
    {
        ImGui::EndChild();
        return;
    }
    m_view.SetArea({{position.x, position.y}, {position.x + size.x, position.y + size.y}});
    ImGui::InvisibleButton("##GraphSurface", size,
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight
                               | ImGuiButtonFlags_MouseButtonMiddle);
    ImGui::SetItemKeyOwner(ImGuiMod_Alt); // Alt pans, and must not open the menus.
    const bool isHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)
        && !frame.isInputBlocked;
    if (m_dropTarget && ImGui::BeginDragDropTarget())
    {
        const glm::vec2 point = m_view.ToCanvas({ImGui::GetIO().MousePos.x, ImGui::GetIO().MousePos.y});
        m_dropTarget(point);
        ImGui::EndDragDropTarget();
    }

    const GraphGeometry::Metrics metrics;
    m_geometry.Build(m_document.GetContent(), metrics);
    if (m_isFrameAllWanted)
    {
        if (const auto bounds = m_geometry.GetBounds())
        {
            m_view.Frame(*bounds, scale, frame.coveredWidth);
        }
        m_isFrameAllWanted = false;
    }
    if (m_reveal)
    {
        if (const GraphRect* const rect = m_geometry.FindNode(m_reveal))
        {
            m_view.CenterOn(rect->GetCenter());
        }
        m_reveal = {};
    }

    const ImGuiIO& io = ImGui::GetIO();
    const bool isOverMinimap = m_minimap.Draw(m_geometry, m_selection, m_view);
    GraphCanvasInput input;
    input.m_mouse = {io.MousePos.x, io.MousePos.y};
    input.m_mouseDelta = {io.MouseDelta.x, io.MouseDelta.y};
    input.m_wheel = io.MouseWheel;
    input.m_isHovered = isHovered && !isOverMinimap;
    input.m_isLeftPressed = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    input.m_isLeftDown = ImGui::IsMouseDown(ImGuiMouseButton_Left);
    input.m_isLeftDoubleClicked = ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
    input.m_isRightPressed = ImGui::IsMouseClicked(ImGuiMouseButton_Right);
    input.m_isMiddlePressed = ImGui::IsMouseClicked(ImGuiMouseButton_Middle);
    input.m_isMiddleDown = ImGui::IsMouseDown(ImGuiMouseButton_Middle);
    input.m_isAdditive = io.KeyCtrl || io.KeyShift;
    input.m_isPanKeyDown = io.KeyAlt || ImGui::IsKeyDown(ImGuiKey_Space);
    input.m_isEscapePressed = ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    if (input.m_isHovered && (input.m_isLeftPressed || input.m_isRightPressed || input.m_isMiddlePressed))
    {
        ImGui::SetWindowFocus(); // The keys are of who has the focus.
    }
    if (frame.isInputBlocked)
    {
        m_interaction.Cancel(m_document);
    }
    else
    {
        NodeGraphInteraction::Output result =
            m_interaction.Update(input, m_document, m_geometry, m_view, m_selection);
        if (!result.m_status.empty())
        {
            m_status = std::move(result.m_status);
            m_statusSeconds = kStatusSeconds;
        }
        if (result.m_menu)
        {
            m_menu = *result.m_menu;
            if (m_menu.m_kind == NodeGraphInteraction::MenuKind::AddNode)
            {
                m_addMenu.Open(m_menu.m_position, m_menu.m_pin);
            }
            else
            {
                ImGui::OpenPopup(kContextPopup);
            }
        }
    }
    if (wantsAdd)
    {
        m_addMenu.Open(m_view.GetVisible().GetCenter());
    }

    // The keys, only with the focus.
    if (ImGui::IsWindowFocused() && !io.WantTextInput && !frame.isInputBlocked && !m_interaction.IsBusy())
    {
        const glm::vec2 cursor = isHovered ? m_view.ToCanvas(input.m_mouse) : m_view.GetVisible().GetCenter();
        if (ImGui::IsKeyPressed(ImGuiKey_Tab, false))
        {
            m_addMenu.Open(cursor);
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Home, false))
        {
            m_isFrameAllWanted = true;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_F, false) && !io.KeyCtrl && m_selection.GetActive())
        {
            if (const GraphRect* const rect = m_geometry.FindNode(m_selection.GetActive()))
            {
                m_view.Frame(*rect, scale);
            }
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Delete, false))
        {
            if (const auto connection = m_selection.GetConnection())
            {
                static_cast<void>(NodeGraphOperations::Disconnect(
                    m_document, {connection->m_toNode, connection->m_input, false}));
            }
            else if (m_selection.GetGroup() != 0)
            {
                static_cast<void>(NodeGraphOperations::Ungroup(m_document, m_selection.GetGroup()));
            }
            else if (m_selection.GetComment() != 0)
            {
                static_cast<void>(NodeGraphOperations::RemoveComment(m_document, m_selection.GetComment()));
            }
            else
            {
                static_cast<void>(NodeGraphOperations::RemoveNodes(m_document, Selected(m_selection)));
            }
        }
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_A, false))
        {
            std::vector<core::NodeId> all;
            for (const GraphGeometry::Node& node : m_geometry.GetNodes())
            {
                all.push_back(node.m_node);
            }
            m_selection.SetNodes(std::move(all));
        }
        const bool isCut = io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_X, false);
        if (isCut || (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_C, false)))
        {
            m_clipboard = NodeGraphOperations::Copy(m_document, Selected(m_selection));
            if (isCut)
            {
                static_cast<void>(NodeGraphOperations::RemoveNodes(m_document, Selected(m_selection)));
            }
        }
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_V, false))
        {
            m_selection.SetNodes(NodeGraphOperations::Paste(m_document, m_clipboard, cursor));
        }
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_D, false))
        {
            const GraphFragment copy = NodeGraphOperations::Copy(m_document, Selected(m_selection));
            m_selection.SetNodes(NodeGraphOperations::Paste(m_document, copy, copy.m_origin + glm::vec2(32.0f)));
        }
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_G, false))
        {
            static_cast<void>(NodeGraphOperations::Group(m_document, "Group", Selected(m_selection)));
        }
    }

    // The graph may have changed: what is drawn is what there is now.
    m_selection.Prune(m_document.GetContent());
    m_geometry.Build(m_document.GetContent(), metrics);
    NodeGraphPainter::Draw(m_document, m_geometry, m_view, m_selection, m_interaction, frame.notes, input.m_mouse,
                           input.m_isHovered);
    static_cast<void>(m_minimap.Draw(m_geometry, m_selection, m_view)); // Over the nodes.

    if (const core::NodeType* const type = m_addMenu.Draw(m_document))
    {
        const core::NodeId added =
            NodeGraphOperations::AddNode(m_document, *type, m_addMenu.GetPosition(), m_addMenu.GetWire());
        if (added)
        {
            m_selection.SetNodes({added});
        }
    }
    if (ImGui::BeginPopup(kContextPopup))
    {
        using Kind = NodeGraphInteraction::MenuKind;
        if (m_menu.m_kind == Kind::Node)
        {
            const core::NodeId active = m_selection.GetActive();
            const auto variants = NodeSearch::FindVariants(m_document, active);
            if (!variants.empty() && ImGui::BeginMenu("Change Type"))
            {
                for (const core::NodeType* const type : variants)
                {
                    if (ImGui::MenuItem(NameOf(*type, core::NodeMetadata::kVariant)))
                    {
                        m_selection.SetNodes({NodeGraphOperations::ChangeVariant(m_document, active, *type)});
                    }
                }
                ImGui::EndMenu();
            }
            if (ImGui::MenuItem("Duplicate", "Ctrl+D"))
            {
                const GraphFragment copy = NodeGraphOperations::Copy(m_document, Selected(m_selection));
                m_selection.SetNodes(NodeGraphOperations::Paste(m_document, copy, copy.m_origin + glm::vec2(32.0f)));
            }
            if (ImGui::MenuItem("Copy", "Ctrl+C"))
            {
                m_clipboard = NodeGraphOperations::Copy(m_document, Selected(m_selection));
            }
            if (ImGui::MenuItem("Group", "Ctrl+G"))
            {
                static_cast<void>(NodeGraphOperations::Group(m_document, "Group", Selected(m_selection)));
            }
            if (ImGui::MenuItem("Delete", "Del"))
            {
                static_cast<void>(NodeGraphOperations::RemoveNodes(m_document, Selected(m_selection)));
            }
        }
        else if (m_menu.m_kind == Kind::Pin && m_menu.m_pin)
        {
            if (ImGui::MenuItem("Disconnect"))
            {
                static_cast<void>(NodeGraphOperations::Disconnect(m_document, *m_menu.m_pin));
            }
        }
        else if (m_menu.m_kind == Kind::Wire && m_selection.GetConnection())
        {
            if (ImGui::MenuItem("Delete Connection", "Del"))
            {
                const core::GraphConnection connection = *m_selection.GetConnection();
                static_cast<void>(
                    NodeGraphOperations::Disconnect(m_document, {connection.m_toNode, connection.m_input, false}));
            }
        }
        else if (m_menu.m_kind == Kind::Group)
        {
            if (ImGui::MenuItem("Ungroup", "Del"))
            {
                static_cast<void>(NodeGraphOperations::Ungroup(m_document, m_selection.GetGroup()));
            }
        }
        else if (m_menu.m_kind == Kind::Comment)
        {
            if (ImGui::MenuItem("Delete Comment", "Del"))
            {
                static_cast<void>(NodeGraphOperations::RemoveComment(m_document, m_selection.GetComment()));
            }
        }
        ImGui::EndPopup();
    }
    ImGui::EndChild();
}

} // namespace reality::editor
