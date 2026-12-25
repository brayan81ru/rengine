#include <RealityEditor/NodeGraph/NodeGraphCanvas.h>

#include "NodeGraphPainter.h"

#include "../Inspector/MetadataReader.h"
#include "../Inspector/ValueField.h"

#include <RealityCore/CurveParams/ColorGradient.h>
#include <RealityCore/NodeGraph/AnnotatedGraph.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityCore/NodeGraph/NodeMetadata.h>
#include <RealityCore/NodeGraph/NodeType.h>
#include <RealityEditor/Commands/PropertyEditSession.h>
#include <RealityEditor/Inspector/IPropertyDrawer.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Inspector/InspectorRegistry.h>
#include <RealityEditor/Properties/PropertyAddress.h>
#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEditor/Properties/PropertyReading.h>
#include <RealityEditor/NodeGraph/GraphCanvasInput.h>
#include <RealityEditor/NodeGraph/GraphFragment.h>
#include <RealityEditor/NodeGraph/INodeGraphDocument.h>
#include <RealityEditor/NodeGraph/NodeGraphOperations.h>
#include <RealityEditor/NodeGraph/NodePropertySource.h>
#include <RealityEditor/NodeGraph/NodeSearch.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Widgets/Button.h>
#include <RealityEditorUI/Widgets/CurveField.h>
#include <RealityEditorUI/Widgets/GradientField.h>
#include <RealityEditorUI/Widgets/TextField.h>

#include <imgui.h>

#include <algorithm>
#include <utility>
#include <variant>
#include <vector>

namespace reality::editor
{
namespace
{

constexpr const char* kContextPopup = "##GraphContext";
constexpr float kStatusSeconds = 4.0f;
constexpr float kDetailZoom = 0.72f; // Under it, no fields.
constexpr float kDuplicateOffset = 32.0f;
constexpr float kLabelInset = 11.0f; // From the side of a node to the name of a pin, as the painter writes it.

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
}

void NodeGraphCanvas::CopySelection()
{
    GraphFragment fragment = NodeGraphOperations::Copy(m_document, Selected(m_selection));
    if (!fragment.IsEmpty()) // Such as with only the output: what was copied stays.
    {
        m_clipboard = std::move(fragment);
    }
}

void NodeGraphCanvas::DuplicateSelection()
{
    const GraphFragment copy = NodeGraphOperations::Copy(m_document, Selected(m_selection));
    if (!copy.IsEmpty())
    {
        m_selection.SetNodes(
            NodeGraphOperations::Paste(m_document, copy, copy.m_origin + glm::vec2(kDuplicateOffset)));
    }
}

void NodeGraphCanvas::RemoveSelection()
{
    if (const auto connection = m_selection.GetConnection())
    {
        static_cast<void>(
            NodeGraphOperations::Disconnect(m_document, {connection->m_toNode, connection->m_input, false}));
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

// The values of the active node, in their rows: its properties and the constants of the inputs that nothing feeds.
void NodeGraphCanvas::DrawFields(const Frame& frame, core::NodeId node, const GraphRect& area)
{
    const core::GraphNode* const found = m_document.GetContent().m_graph.FindNode(node);
    const GraphRect* const rect = m_geometry.FindNode(node);
    if (found == nullptr || rect == nullptr)
    {
        return;
    }
    const InspectorContext& context = *frame.inspector;
    const core::NodeType& type = *found->m_type;
    const float zoom = m_view.GetZoom();
    const float width = rect->m_max.x - rect->m_min.x;
    const ImGuiStyle& style = ImGui::GetStyle();
    const float uiScale = editorui::EditorTheme::Get().GetScale();

    ImGui::PushID(static_cast<int>(node.m_value));
    ImGui::PushFont(nullptr, style.FontSizeBase * zoom / uiScale);
    const float rowHeight = GraphGeometry::Metrics{}.m_propertyRowHeight;

    // left and right: of the canvas. rows: of a property, for the height of the field.
    const auto field = [&](PropertyAddress address, float left, float right, float top, float height) {
        const glm::vec2 min = m_view.ToScreen({left, top});
        const glm::vec2 max = m_view.ToScreen({right, top + height});
        // A field that leaves the view would scroll it.
        if (min.x < area.m_min.x || min.y < area.m_min.y || max.x > area.m_max.x || max.y > area.m_max.y)
        {
            return;
        }
        const PropertyHandle handle(m_properties, {PropertyObject{node.m_value}}, std::move(address));
        const PropertyDescription description = handle.Describe();
        if (!description || MetadataReader::GetFlag(*description.m_metadata, core::PropertyMetadata::kHidden))
        {
            return;
        }
        PropertyReading reading = handle.Read();
        if (!reading.m_value)
        {
            return;
        }
        // One row, or the whole height of a curve or a gradient.
        const float wanted = std::max((max.y - min.y) - 4.0f * zoom, 1.0f);
        const float padding = std::max((wanted - ImGui::GetFontSize()) * 0.5f, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f * zoom, padding));
        ImGui::SetCursorScreenPos(ImVec2(min.x, min.y + 2.0f * zoom));
        ImGui::PushID(description.m_name.data(), description.m_name.data() + description.m_name.size());
        ImGui::PushItemWidth(max.x - min.x);
        ImGui::BeginGroup();
        ImGui::SetNextItemWidth(max.x - min.x);
        if (IPropertyDrawer* const drawer = context.registry.FindDrawer(description))
        {
            drawer->Draw(context, handle, description, reading);
        }
        else
        {
            const editorui::EditResult result =
                ValueField::Draw(context, *description.m_type, *description.m_metadata, reading.m_value.m_value, 0);
            static_cast<void>(context.session.Apply(handle, result, reading.m_value));
        }
        ImGui::EndGroup();
        ImGui::PopItemWidth();
        ImGui::PopID();
        ImGui::PopStyleVar();
    };

    // In units of the canvas, with the font that the painter writes the names in.
    const auto labelWidth = [zoom](const core::PinDesc& pin) {
        const auto found = pin.m_metadata.find(core::NodeMetadata::kDisplayName);
        const std::string* const text =
            found == pin.m_metadata.end() ? nullptr : std::get_if<std::string>(&found->second);
        return ImGui::CalcTextSize(text != nullptr ? text->c_str() : pin.m_name.c_str()).x / zoom;
    };

    for (const PropertyAddress& address : m_properties.GetProperties(node))
    {
        const auto index = type.FindProperty(std::string_view(address.m_path).substr(address.m_path.find('.') + 1));
        if (!index || GraphGeometry::GetPropertySpan(type, *index) == 0)
        {
            continue;
        }
        const GraphRect row = m_geometry.GetPropertyRow(node, *index);
        const float left = rect->m_min.x + (GraphGeometry::GetPropertySpan(type, *index) > 1 ? 10.0f : width * 0.38f);
        field(address, left, rect->m_max.x - 8.0f, row.m_min.y,
              static_cast<float>(GraphGeometry::GetPropertySpan(type, *index)) * rowHeight);
    }
    for (const PropertyAddress& address : m_properties.GetInputs(node))
    {
        const auto index = type.FindInput(std::string_view(address.m_path).substr(address.m_path.find('.') + 1));
        if (!index || !m_document.GetContent().m_graph.GetIncoming(node, *index).empty())
        {
            continue;
        }
        const GraphRect row = m_geometry.GetInputRow(node, *index);
        // Between the names of the two pins of that row.
        const float left = rect->m_min.x + kLabelInset + labelWidth(type.m_inputs[*index]) + 8.0f;
        const float right = *index < type.m_outputs.size()
            ? rect->m_max.x - kLabelInset - labelWidth(type.m_outputs[*index]) - 8.0f
            : rect->m_max.x - 8.0f;
        field(address, left, right, row.m_min.y, row.m_max.y - row.m_min.y);
    }
    ImGui::PopFont();
    ImGui::PopID();
}

void NodeGraphCanvas::DrawPreviews(core::NodeId active)
{
    const GraphRect visible = m_view.GetVisible();
    const float zoom = m_view.GetZoom();
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    for (const core::GraphNode& node : m_document.GetContent().m_graph.GetNodes())
    {
        const GraphRect* const rect = m_geometry.FindNode(node.m_id);
        if (node.m_id == active || rect == nullptr || !visible.Intersects(*rect))
        {
            continue;
        }
        for (std::uint32_t i = 0; i < node.m_properties.size(); ++i)
        {
            const core::GraphObject* const object = std::get_if<core::GraphObject>(&node.m_properties[i]);
            if (object == nullptr)
            {
                continue;
            }
            auto cached = std::ranges::find_if(m_previews, [&](const Preview& preview) {
                return preview.m_node == node.m_id && preview.m_property == i;
            });
            if (cached == m_previews.end())
            {
                cached = m_previews.insert(m_previews.end(), Preview{node.m_id, i, {}, {}});
            }
            if (!cached->m_value || cached->m_archive != object->m_archive)
            {
                cached->m_archive = object->m_archive;
                cached->m_value = m_properties.Read(
                    {node.m_id.m_value},
                    {node.m_type->m_name, "Property." + node.m_type->m_properties[i].m_name});
            }
            const GraphRect row = m_geometry.GetPropertyRow(node.m_id, i);
            const glm::vec2 min = m_view.ToScreen({row.m_min.x + 10.0f, row.m_min.y + 2.0f});
            const glm::vec2 max = m_view.ToScreen({row.m_max.x - 10.0f, row.m_max.y - 2.0f});
            const ImVec2 a(min.x, min.y);
            const ImVec2 b(max.x, max.y);
            if (zoom < kDetailZoom || !cached->m_value)
            {
                continue;
            }
            if (const auto* const gradient = cached->m_value.Get<core::ColorGradient>())
            {
                editorui::GradientField::DrawPreview(drawList, a, b, *gradient);
            }
            else if (const auto* const one = cached->m_value.Get<core::ParameterCurve<float>>())
            {
                editorui::CurveField::DrawPreview(drawList, a, b, *one);
            }
            else if (const auto* const two = cached->m_value.Get<core::ParameterCurve<glm::vec2>>())
            {
                editorui::CurveField::DrawPreview(drawList, a, b, *two);
            }
            else if (const auto* const three = cached->m_value.Get<core::ParameterCurve<glm::vec3>>())
            {
                editorui::CurveField::DrawPreview(drawList, a, b, *three);
            }
            else if (const auto* const four = cached->m_value.Get<core::ParameterCurve<glm::vec4>>())
            {
                editorui::CurveField::DrawPreview(drawList, a, b, *four);
            }
        }
    }
}

// The menus of a node, a pin, a wire, a group and a comment, as those of the previous editor.
void NodeGraphCanvas::DrawContextMenu()
{
    using Kind = NodeGraphInteraction::MenuKind;
    if (!ImGui::BeginPopup(kContextPopup))
    {
        // A click outside closes the menu without the field knowing it: what was written is kept.
        if (const std::uint32_t id = std::exchange(m_textId, 0u); id != 0)
        {
            static_cast<void>(m_menu.m_kind == Kind::Group
                                  ? NodeGraphOperations::SetGroupName(m_document, id, m_annotationText)
                                  : NodeGraphOperations::SetCommentText(m_document, id, m_annotationText));
        }
        return;
    }
    const core::NodeGraph& graph = m_document.GetContent().m_graph;
    const auto title = [&](core::NodeId id) -> std::string {
        const core::GraphNode* const node = graph.FindNode(id);
        if (node == nullptr)
        {
            return "?";
        }
        const std::string subtitle = m_document.GetSubtitle(id);
        const std::string name = NameOf(*node->m_type, core::NodeMetadata::kDisplayName);
        return subtitle.empty() ? name : name + ": " + subtitle;
    };
    const auto pinTitle = [&](core::NodeId id, std::uint32_t pin, bool isOutput) -> std::string {
        const core::GraphNode* const node = graph.FindNode(id);
        return node == nullptr ? std::string("?")
                               : title(id) + " - " + (isOutput ? node->m_type->m_outputs : node->m_type->m_inputs)[pin].m_name;
    };
    if (m_menu.m_kind == Kind::Node && graph.FindNode(m_selection.GetActive()) != nullptr)
    {
        const core::NodeId active = m_selection.GetActive();
        const std::vector<core::NodeId> nodes = Selected(m_selection);
        const bool isCopyable = std::ranges::any_of(nodes, [&](core::NodeId id) {
            const core::GraphNode* const node = graph.FindNode(id);
            return node != nullptr && !m_document.IsUnique(*node->m_type);
        });
        const bool isConnected = std::ranges::any_of(graph.GetConnections(), [&](const core::GraphConnection& c) {
            return m_selection.Contains(c.m_fromNode) || m_selection.Contains(c.m_toNode);
        });
        if (nodes.size() > 1)
        {
            ImGui::TextDisabled("%zu nodes", nodes.size());
        }
        else
        {
            ImGui::TextDisabled("%s", title(active).c_str());
        }
        ImGui::Separator();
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
        if (ImGui::MenuItem("Cut", "Ctrl+X", false, isCopyable))
        {
            CopySelection();
            RemoveSelection();
        }
        if (ImGui::MenuItem("Copy", "Ctrl+C", false, isCopyable))
        {
            CopySelection();
        }
        if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, isCopyable))
        {
            DuplicateSelection();
        }
        if (ImGui::MenuItem("Disconnect All", nullptr, false, isConnected))
        {
            static_cast<void>(NodeGraphOperations::DisconnectNodes(m_document, nodes));
        }
        if (ImGui::MenuItem("Frame Node", "F"))
        {
            if (const GraphRect* const rect = m_geometry.FindNode(active))
            {
                m_view.Frame(*rect, editorui::EditorTheme::Get().GetScale());
            }
        }
        if (nodes.size() == 1 && m_nodeMenu)
        {
            m_nodeMenu(active);
        }
        if (ImGui::MenuItem("Group", "Ctrl+G"))
        {
            static_cast<void>(NodeGraphOperations::Group(m_document, "Group", nodes));
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Delete", "Del", false, isCopyable))
        {
            RemoveSelection();
        }
    }
    else if (m_menu.m_kind == Kind::Pin && m_menu.m_pin && graph.FindNode(m_menu.m_pin->m_node) != nullptr)
    {
        const GraphPinRef pin = *m_menu.m_pin;
        ImGui::TextDisabled("%s", pinTitle(pin.m_node, pin.m_pin, pin.m_isOutput).c_str());
        ImGui::Separator();
        std::vector<core::GraphConnection> connections;
        for (const core::GraphConnection& c : graph.GetConnections())
        {
            if (pin.m_isOutput ? c.m_fromNode == pin.m_node && c.m_output == pin.m_pin
                               : c.m_toNode == pin.m_node && c.m_input == pin.m_pin)
            {
                connections.push_back(c);
            }
        }
        // An output can feed several inputs: each one on its own.
        for (std::size_t i = 0; i < connections.size(); ++i)
        {
            const core::GraphConnection& c = connections[i];
            const std::string label = "Disconnect "
                + (pin.m_isOutput ? pinTitle(c.m_toNode, c.m_input, false) : pinTitle(c.m_fromNode, c.m_output, true));
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::MenuItem(label.c_str()))
            {
                static_cast<void>(NodeGraphOperations::Disconnect(m_document, {c.m_toNode, c.m_input, false}));
            }
            ImGui::PopID();
        }
        if (connections.size() > 1)
        {
            ImGui::Separator();
            if (ImGui::MenuItem("Disconnect All"))
            {
                static_cast<void>(NodeGraphOperations::Disconnect(m_document, pin));
            }
        }
        if (connections.empty())
        {
            ImGui::TextDisabled("Not connected");
        }
    }
    else if (m_menu.m_kind == Kind::Wire && m_selection.GetConnection())
    {
        const core::GraphConnection connection = *m_selection.GetConnection();
        ImGui::TextDisabled("Connection");
        ImGui::Text("From  %s", pinTitle(connection.m_fromNode, connection.m_output, true).c_str());
        ImGui::Text("To  %s", pinTitle(connection.m_toNode, connection.m_input, false).c_str());
        ImGui::Separator();
        if (ImGui::MenuItem("Select Source Node"))
        {
            m_selection.SetNodes({connection.m_fromNode});
        }
        if (ImGui::MenuItem("Select Target Node"))
        {
            m_selection.SetNodes({connection.m_toNode});
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Delete Connection", "Del"))
        {
            RemoveSelection();
        }
    }
    else if (m_menu.m_kind == Kind::Group && m_selection.GetGroup() != 0)
    {
        const std::uint32_t group = m_selection.GetGroup();
        const auto& groups = m_document.GetContent().m_annotations.m_groups;
        const auto found = std::ranges::find(groups, group, &core::GraphGroup::m_id);
        if (m_textId != group && found != groups.end())
        {
            m_textId = group;
            m_annotationText = found->m_name;
        }
        ImGui::TextDisabled("Group");
        ImGui::SetNextItemWidth(220.0f * editorui::EditorTheme::Get().GetScale());
        if (editorui::TextField("##GroupName", m_annotationText, "Name").finished)
        {
            static_cast<void>(NodeGraphOperations::SetGroupName(m_document, group, m_annotationText));
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Ungroup", "Del"))
        {
            m_textId = 0;
            RemoveSelection();
        }
    }
    else if (m_menu.m_kind == Kind::Comment && m_selection.GetComment() != 0)
    {
        const std::uint32_t comment = m_selection.GetComment();
        const auto& comments = m_document.GetContent().m_annotations.m_comments;
        const auto found = std::ranges::find(comments, comment, &core::GraphComment::m_id);
        if (m_textId != comment && found != comments.end())
        {
            m_textId = comment;
            m_annotationText = found->m_text;
        }
        ImGui::TextDisabled("Comment");
        ImGui::SetNextItemWidth(260.0f * editorui::EditorTheme::Get().GetScale());
        if (editorui::TextAreaField("##CommentText", m_annotationText).finished)
        {
            static_cast<void>(NodeGraphOperations::SetCommentText(m_document, comment, m_annotationText));
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Delete Comment", "Del"))
        {
            m_textId = 0;
            RemoveSelection();
        }
    }
    else
    {
        ImGui::CloseCurrentPopup(); // What it was of is gone, such as after an undo.
    }
    ImGui::EndPopup();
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
    if (editorui::Button("Comment"))
    {
        const glm::vec2 center = m_view.GetVisible().GetCenter() - core::GraphComment{}.m_size * 0.5f;
        m_selection.SetComment(NodeGraphOperations::AddComment(m_document, center));
    }
    ImGui::SameLine();
    if (editorui::Button("Auto Layout") && NodeGraphOperations::Arrange(m_document))
    {
        m_isFrameAllWanted = true;
    }
    ImGui::SameLine();
    if (editorui::Button(m_isFocusMode ? "Exit Focus" : "Focus",
                         m_isFocusMode ? editorui::ButtonStyle::Primary : editorui::ButtonStyle::Normal))
    {
        m_isFocusMode = !m_isFocusMode;
        m_isFrameAllWanted = true;
    }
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
    ImGui::SetNextItemAllowOverlap(); // The fields of the active node are over it.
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
            RemoveSelection();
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
            CopySelection();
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
            DuplicateSelection();
        }
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_G, false))
        {
            static_cast<void>(NodeGraphOperations::Group(m_document, "Group", Selected(m_selection)));
        }
    }

    // The graph may have changed: what is drawn is what there is now.
    m_selection.Prune(m_document.GetContent());
    m_geometry.Build(m_document.GetContent(), metrics);
    const core::NodeId fields = frame.inspector != nullptr && m_view.GetZoom() >= kDetailZoom
        ? m_selection.GetActive()
        : core::NodeId{};
    NodeGraphPainter::Draw(m_document, m_geometry, m_view, m_selection, m_interaction, frame.notes, input.m_mouse,
                           input.m_isHovered, fields);
    DrawPreviews(fields);
    static_cast<void>(m_minimap.Draw(m_geometry, m_selection, m_view)); // Over the nodes.
    if (fields)
    {
        DrawFields(frame, fields,
                   {{position.x, position.y}, {position.x + size.x, position.y + size.y}});
    }

    if (const core::NodeType* const type = m_addMenu.Draw(m_document))
    {
        const core::NodeId added =
            NodeGraphOperations::AddNode(m_document, *type, m_addMenu.GetPosition(), m_addMenu.GetWire());
        if (added)
        {
            m_selection.SetNodes({added});
        }
    }
    DrawContextMenu();
    ImGui::EndChild();
}

} // namespace reality::editor
