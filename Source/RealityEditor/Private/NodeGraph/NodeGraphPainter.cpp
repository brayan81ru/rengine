#include "NodeGraphPainter.h"

#include "GraphWireCurve.h"

#include <RealityCore/NodeGraph/AnnotatedGraph.h>
#include <RealityCore/NodeGraph/NodeGraphSchema.h>
#include <RealityCore/NodeGraph/NodeMetadata.h>
#include <RealityCore/NodeGraph/NodeType.h>
#include <RealityCore/NodeGraph/PinType.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityEditor/NodeGraph/GraphGeometry.h>
#include <RealityEditor/NodeGraph/GraphSelection.h>
#include <RealityEditor/NodeGraph/GraphViewTransform.h>
#include <RealityEditor/NodeGraph/INodeGraphDocument.h>
#include <RealityEditor/NodeGraph/NodeGraphInteraction.h>
#include <RealityEditorUI/Theme/EditorTheme.h>

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <variant>

namespace reality::editor
{
namespace
{

constexpr float kDetailZoom = 0.72f; // Under it, no small text.
constexpr float kRounding = 8.0f;
constexpr float kPinRadius = 5.0f;
constexpr float kWireThickness = 2.5f;
constexpr float kGridSize = 20.0f;

struct Canvas
{
    ImDrawList& drawList;
    const GraphViewTransform& view;
    const editorui::EditorPalette& palette;
    float zoom = 1.0f;
    float scale = 1.0f; // Of the interface, for the lines.

    ImVec2 ToScreen(const glm::vec2& point) const noexcept
    {
        const glm::vec2 screen = view.ToScreen(point);
        return {screen.x, screen.y};
    }
};

ImU32 Color(const ImVec4& color, float alpha = 1.0f) noexcept
{
    return ImGui::ColorConvertFloat4ToU32({color.x, color.y, color.z, color.w * alpha});
}

std::string_view Text(const core::Metadata& metadata, std::string_view key) noexcept
{
    const auto found = metadata.find(key);
    const std::string* const text = found == metadata.end() ? nullptr : std::get_if<std::string>(&found->second);
    return text != nullptr ? std::string_view(*text) : std::string_view();
}

ImVec4 TypeColor(const editorui::EditorPalette& palette, const core::NodeGraphSchema& schema, core::PinTypeId id)
{
    const core::PinType* const type = schema.FindPinType(id);
    if (type == nullptr)
    {
        return palette.graphTypeString;
    }
    switch (type->m_valueType)
    {
    case core::GraphValueType::Bool: return palette.graphTypeBool;
    case core::GraphValueType::Int: return palette.graphTypeInt;
    case core::GraphValueType::Float:
    case core::GraphValueType::Double: return palette.graphTypeFloat;
    case core::GraphValueType::Vec2: return palette.graphTypeVec2;
    case core::GraphValueType::Vec3:
    case core::GraphValueType::DVec3: return palette.graphTypeVec3;
    case core::GraphValueType::Vec4:
    case core::GraphValueType::Quat: return palette.graphTypeVec4;
    case core::GraphValueType::String: return palette.graphTypeString;
    default: return palette.graphTypeTexture; // What has no constant, such as a texture.
    }
}

ImVec4 CategoryColor(const editorui::EditorPalette& palette, std::string_view category)
{
    category = category.substr(0, category.find('/'));
    return category == "Output"     ? palette.graphCategoryOutput
        : category == "Input"       ? palette.graphCategoryInput
        : category == "Math"        ? palette.graphCategoryMath
        : category == "Texture"     ? palette.graphCategoryTexture
        : category == "Vector"      ? palette.graphCategoryVector
        : category == "UV"          ? palette.graphCategoryVector
        : category == "Color"       ? palette.graphCategoryArtistic
        : category == "Parameter"   ? palette.graphCategoryProperty
                                    : palette.graphCategoryUtility;
}

// Cut with "..." at width. buffer is what is drawn.
void AddText(const Canvas& canvas, const ImVec2& position, float size, ImU32 color, std::string_view text, float width,
             bool isRight = false)
{
    if (text.empty() || width <= 0.0f)
    {
        return;
    }
    ImFont* const font = ImGui::GetFont();
    const char* const begin = text.data();
    const char* const end = begin + text.size();
    ImVec2 measured = font->CalcTextSizeA(size, FLT_MAX, 0.0f, begin, end);
    char buffer[160];
    const char* drawnBegin = begin;
    const char* drawnEnd = end;
    if (measured.x > width)
    {
        const float dots = font->CalcTextSizeA(size, FLT_MAX, 0.0f, "...").x;
        const char* cut = begin;
        font->CalcTextSizeA(size, std::max(width - dots, 0.0f), 0.0f, begin, end, &cut);
        std::snprintf(buffer, sizeof(buffer), "%.*s...", static_cast<int>(cut - begin), begin);
        drawnBegin = buffer;
        drawnEnd = buffer + std::strlen(buffer);
        measured = font->CalcTextSizeA(size, FLT_MAX, 0.0f, drawnBegin, drawnEnd);
    }
    canvas.drawList.AddText(font, size, {isRight ? position.x - measured.x : position.x, position.y}, color, drawnBegin,
                            drawnEnd);
}

void Summarize(const core::GraphValue& value, char* text, std::size_t size)
{
    text[0] = '\0';
    if (const bool* const flag = std::get_if<bool>(&value))
    {
        std::snprintf(text, size, "%s", *flag ? "True" : "False");
    }
    else if (const std::int64_t* const number = std::get_if<std::int64_t>(&value))
    {
        std::snprintf(text, size, "%lld", static_cast<long long>(*number));
    }
    else if (const float* const one = std::get_if<float>(&value))
    {
        std::snprintf(text, size, "%.3g", static_cast<double>(*one));
    }
    else if (const glm::vec2* const two = std::get_if<glm::vec2>(&value))
    {
        std::snprintf(text, size, "%.2g, %.2g", static_cast<double>(two->x), static_cast<double>(two->y));
    }
    else if (const glm::vec3* const three = std::get_if<glm::vec3>(&value))
    {
        std::snprintf(text, size, "%.2g, %.2g, %.2g", static_cast<double>(three->x), static_cast<double>(three->y),
                      static_cast<double>(three->z));
    }
    else if (const glm::vec4* const four = std::get_if<glm::vec4>(&value))
    {
        std::snprintf(text, size, "%.2g, %.2g, %.2g, %.2g", static_cast<double>(four->x),
                      static_cast<double>(four->y), static_cast<double>(four->z), static_cast<double>(four->w));
    }
}

void DrawGrid(const Canvas& canvas)
{
    const GraphRect& area = canvas.view.GetArea();
    canvas.drawList.AddRectFilled({area.m_min.x, area.m_min.y}, {area.m_max.x, area.m_max.y},
                                  Color(canvas.palette.graphBg));
    float step = kGridSize;
    while (step * canvas.zoom < 7.0f)
    {
        step *= 5.0f;
    }
    const GraphRect visible = canvas.view.GetVisible();
    for (int i = static_cast<int>(std::floor(visible.m_min.x / step));
         i <= static_cast<int>(std::ceil(visible.m_max.x / step)); ++i)
    {
        const float x = canvas.view.ToScreen({static_cast<float>(i) * step, 0.0f}).x;
        canvas.drawList.AddLine({x, area.m_min.y}, {x, area.m_max.y},
                                Color(i % 5 == 0 ? canvas.palette.graphGridMajor : canvas.palette.graphGrid));
    }
    for (int i = static_cast<int>(std::floor(visible.m_min.y / step));
         i <= static_cast<int>(std::ceil(visible.m_max.y / step)); ++i)
    {
        const float y = canvas.view.ToScreen({0.0f, static_cast<float>(i) * step}).y;
        canvas.drawList.AddLine({area.m_min.x, y}, {area.m_max.x, y},
                                Color(i % 5 == 0 ? canvas.palette.graphGridMajor : canvas.palette.graphGrid));
    }
}

void DrawWire(const Canvas& canvas, const ImVec2& from, const ImVec2& to, ImU32 color, float thickness)
{
    const float control = GetWireControlOffset({from.x, from.y}, {to.x, to.y}, canvas.zoom);
    const ImVec2 p1(from.x + control, from.y);
    const ImVec2 p2(to.x - control, to.y);
    canvas.drawList.AddBezierCubic(from, p1, p2, to, IM_COL32(10, 10, 12, 190), thickness + 2.5f * canvas.zoom);
    canvas.drawList.AddBezierCubic(from, p1, p2, to, color, thickness);
}

void DrawAnnotations(const Canvas& canvas, const core::AnnotatedGraph& content, const GraphGeometry& geometry,
                     const GraphSelection& selection)
{
    const float size = ImGui::GetFontSize() / canvas.scale * canvas.zoom;
    for (const GraphGeometry::Group& group : geometry.GetGroups())
    {
        const auto found = std::ranges::find(content.m_annotations.m_groups, group.m_id, &core::GraphGroup::m_id);
        if (found == content.m_annotations.m_groups.end())
        {
            continue;
        }
        const bool isSelected = selection.GetGroup() == group.m_id;
        const ImVec4 base(found->m_color.r, found->m_color.g, found->m_color.b, 1.0f);
        const ImVec2 min = canvas.ToScreen(group.m_rect.m_min);
        const ImVec2 max = canvas.ToScreen(group.m_rect.m_max);
        const ImVec2 titleMax = canvas.ToScreen(group.m_title.m_max);
        canvas.drawList.AddRectFilled(min, max, Color(base, isSelected ? 0.16f : 0.09f), kRounding * canvas.zoom);
        canvas.drawList.AddRectFilled(min, titleMax, Color(base, isSelected ? 0.42f : 0.28f), kRounding * canvas.zoom,
                                      ImDrawFlags_RoundCornersTop);
        canvas.drawList.AddRect(min, max, isSelected ? Color(canvas.palette.graphSelection) : Color(base, 0.6f),
                                kRounding * canvas.zoom);
        AddText(canvas, {min.x + 10.0f * canvas.zoom, min.y + (titleMax.y - min.y - size) * 0.5f}, size,
                Color(canvas.palette.text), found->m_name, max.x - min.x - 20.0f * canvas.zoom);
    }
    for (const GraphGeometry::Group& comment : geometry.GetComments())
    {
        const auto found = std::ranges::find(content.m_annotations.m_comments, comment.m_id, &core::GraphComment::m_id);
        if (found == content.m_annotations.m_comments.end())
        {
            continue;
        }
        const ImVec2 min = canvas.ToScreen(comment.m_rect.m_min);
        const ImVec2 max = canvas.ToScreen(comment.m_rect.m_max);
        canvas.drawList.AddRectFilled(min, max, Color(canvas.palette.graphNodeBg, 0.75f), 4.0f * canvas.zoom);
        canvas.drawList.AddRect(min, max,
                                selection.GetComment() == comment.m_id ? Color(canvas.palette.graphSelection)
                                                                       : Color(canvas.palette.borderStrong),
                                4.0f * canvas.zoom);
        AddText(canvas, {min.x + 8.0f * canvas.zoom, min.y + 8.0f * canvas.zoom}, size, Color(canvas.palette.text),
                found->m_text, max.x - min.x - 16.0f * canvas.zoom);
    }
}

void DrawNode(const Canvas& canvas, const INodeGraphDocument& document, const GraphGeometry& geometry,
              const core::GraphNode& node, const GraphRect& rect, bool isSelected, const GraphNodeNote* note,
              const std::optional<GraphPinRef>& hoveredPin, const std::optional<GraphPinRef>& wire, bool hasFields)
{
    const core::NodeGraph& graph = document.GetContent().m_graph;
    const core::NodeType& type = *node.m_type;
    const editorui::EditorPalette& palette = canvas.palette;
    const float zoom = canvas.zoom;
    const float rounding = kRounding * zoom;
    const ImVec2 min = canvas.ToScreen(rect.m_min);
    const ImVec2 max = canvas.ToScreen(rect.m_max);
    const float header = 28.0f * zoom;
    const float padding = 10.0f * zoom;
    const bool hasDetail = zoom >= kDetailZoom;
    const float font = ImGui::GetFontSize() / canvas.scale * zoom;

    ImVec4 shadow = palette.overlayShadow;
    shadow.w = isSelected ? 0.65f : 0.45f;
    canvas.drawList.AddRectFilled({min.x + 2.0f * zoom, min.y + 3.0f * zoom}, {max.x + 2.0f * zoom, max.y + 3.0f * zoom},
                                  Color(shadow), rounding);
    canvas.drawList.AddRectFilled(min, {max.x, min.y + header},
                                  Color(CategoryColor(palette, Text(type.m_metadata, core::NodeMetadata::kCategory))),
                                  rounding, ImDrawFlags_RoundCornersTop);
    canvas.drawList.AddRectFilled({min.x, min.y + header}, max, Color(palette.graphNodeBg), rounding,
                                  ImDrawFlags_RoundCornersBottom);
    const ImU32 border = note != nullptr ? Color(note->m_isError ? palette.error : palette.warning)
        : isSelected                     ? Color(palette.graphSelection)
                                         : Color(palette.borderStrong);
    canvas.drawList.AddRect(min, max, border, rounding, 0,
                            (note != nullptr ? 2.5f : isSelected ? 2.0f : 1.0f) * std::max(zoom, 0.6f));

    std::string_view name = Text(type.m_metadata, core::NodeMetadata::kDisplayName);
    name = name.empty() ? std::string_view(type.m_name) : name;
    const std::string subtitle = document.GetSubtitle(node.m_id);
    char title[128];
    std::snprintf(title, sizeof(title), "%.*s%s%s", static_cast<int>(name.size()), name.data(),
                  subtitle.empty() ? "" : ": ", subtitle.c_str());
    const float titleSize = std::max(font, 8.0f);
    if (header >= titleSize * 0.8f)
    {
        AddText(canvas, {min.x + padding, min.y + (header - titleSize) * 0.5f}, titleSize,
                Color(palette.graphNodeHeaderText), title, max.x - min.x - padding * 2.0f);
    }

    const core::PinDesc* wireEnd = nullptr;
    if (wire)
    {
        if (const core::GraphNode* const from = graph.FindNode(wire->m_node))
        {
            wireEnd = &(wire->m_isOutput ? from->m_type->m_outputs : from->m_type->m_inputs)[wire->m_pin];
        }
    }
    const float radius = kPinRadius * zoom;
    for (int side = 0; side < 2; ++side)
    {
        const bool isOutput = side == 1;
        const auto& pins = isOutput ? type.m_outputs : type.m_inputs;
        for (std::uint32_t i = 0; i < pins.size(); ++i)
        {
            const core::PinDesc& pin = pins[i];
            const GraphPinRef reference{node.m_id, i, isOutput};
            const bool isHovered = hoveredPin && *hoveredPin == reference;
            const bool isCompatible = wireEnd == nullptr
                || (isOutput != wire->m_isOutput
                    && (wire->m_isOutput ? graph.GetSchema().IsCompatible(wireEnd->m_type, pin.m_type)
                                         : graph.GetSchema().IsCompatible(pin.m_type, wireEnd->m_type)));
            const bool isConnected = isOutput
                ? std::ranges::any_of(graph.GetConnections(), [&](const core::GraphConnection& c) {
                      return c.m_fromNode == node.m_id && c.m_output == i;
                  })
                : !graph.GetIncoming(node.m_id, i).empty();
            const ImVec4 color = isHovered ? palette.graphSelection : TypeColor(palette, graph.GetSchema(), pin.m_type);
            const ImVec2 center = canvas.ToScreen(geometry.GetPin(reference));
            const float shown = radius * (isHovered ? 1.35f : 1.0f);
            canvas.drawList.AddCircleFilled(center, shown, Color(color, isCompatible ? 1.0f : 0.28f), 16);
            canvas.drawList.AddCircle(center, shown, Color(palette.border), 16, 1.2f * zoom);
            if (isConnected)
            {
                canvas.drawList.AddCircleFilled(center, shown * 0.38f, Color(palette.graphBg), 12);
            }
            if (!hasDetail)
            {
                continue;
            }
            std::string_view label = Text(pin.m_metadata, core::NodeMetadata::kDisplayName);
            label = label.empty() ? std::string_view(pin.m_name) : label;
            const ImU32 labelColor = Color(isCompatible ? palette.text : palette.textMuted);
            const float y = center.y - font * 0.5f;
            const float width = (max.x - min.x) * 0.55f;
            if (isOutput)
            {
                AddText(canvas, {center.x - radius - 6.0f * zoom, y}, font, labelColor, label, width * 0.6f, true);
                continue;
            }
            AddText(canvas, {center.x + radius + 6.0f * zoom, y}, font, labelColor, label, width);
            // The constant of an input that nothing feeds.
            if (!hasFields && !isConnected && type.m_outputs.size() <= i)
            {
                char value[64];
                Summarize(node.m_inputValues[i], value, sizeof(value));
                AddText(canvas, {max.x - padding, y}, font * 0.9f, Color(palette.textMuted), value,
                        (max.x - min.x) * 0.45f, true);
            }
        }
    }
    if (!hasDetail)
    {
        return;
    }
    for (std::uint32_t i = 0; i < type.m_properties.size(); ++i)
    {
        if (GraphGeometry::GetPropertySpan(type, i) == 0)
        {
            continue;
        }
        const GraphRect row = geometry.GetPropertyRow(node.m_id, i);
        const ImVec2 rowMin = canvas.ToScreen(row.m_min);
        const ImVec2 rowMax = canvas.ToScreen(row.m_max);
        const float y = rowMin.y + (rowMax.y - rowMin.y - font) * 0.5f;
        AddText(canvas, {min.x + padding, y}, font * 0.9f, Color(palette.textMuted), type.m_properties[i].m_name,
                (max.x - min.x) * 0.35f);
        if (hasFields)
        {
            continue;
        }
        const core::GraphValue& value = node.m_properties[i];
        const auto isColor = type.m_properties[i].m_metadata.find(core::PropertyMetadata::kColor);
        float right = max.x - padding;
        if (isColor != type.m_properties[i].m_metadata.end())
        {
            ImVec4 swatch(0.0f, 0.0f, 0.0f, 1.0f);
            if (const glm::vec4* const four = std::get_if<glm::vec4>(&value))
            {
                swatch = {four->r, four->g, four->b, 1.0f};
            }
            else if (const glm::vec3* const three = std::get_if<glm::vec3>(&value))
            {
                swatch = {three->r, three->g, three->b, 1.0f};
            }
            canvas.drawList.AddRectFilled({right - 56.0f * zoom, rowMin.y + 4.0f * zoom},
                                          {right, rowMax.y - 4.0f * zoom}, Color(swatch), 3.0f * zoom);
            continue;
        }
        char summary[96];
        Summarize(value, summary, sizeof(summary));
        AddText(canvas, {right, y}, font * 0.9f, Color(palette.text), summary, (max.x - min.x) * 0.6f, true);
    }
}

} // namespace

void NodeGraphPainter::Draw(const INodeGraphDocument& document, const GraphGeometry& geometry,
                            const GraphViewTransform& view, const GraphSelection& selection,
                            const NodeGraphInteraction& interaction, std::span<const GraphNodeNote> notes,
                            const glm::vec2& mouse, bool isHovered, core::NodeId fieldsNode)
{
    const editorui::EditorTheme& theme = editorui::EditorTheme::Get();
    const Canvas canvas{*ImGui::GetWindowDrawList(), view, theme.GetPalette(), view.GetZoom(), theme.GetScale()};
    const core::AnnotatedGraph& content = document.GetContent();
    const core::NodeGraph& graph = content.m_graph;
    const glm::vec2 point = view.ToCanvas(mouse);
    const auto wireStart = interaction.GetWireStart();
    const auto hoveredPin = isHovered ? geometry.HitPin(point, 10.0f / canvas.zoom) : std::nullopt;

    DrawGrid(canvas);
    DrawAnnotations(canvas, content, geometry, selection);
    for (const GraphGeometry::Wire& wire : geometry.GetWires())
    {
        const core::GraphNode* const from = graph.FindNode(wire.m_connection.m_fromNode);
        if (from == nullptr)
        {
            continue;
        }
        const bool isSelected = selection.GetConnection() == wire.m_connection;
        const ImVec4 color = isSelected
            ? canvas.palette.graphSelection
            : TypeColor(canvas.palette, graph.GetSchema(), from->m_type->m_outputs[wire.m_connection.m_output].m_type);
        DrawWire(canvas, canvas.ToScreen(wire.m_from), canvas.ToScreen(wire.m_to), Color(color, 0.9f),
                 kWireThickness * canvas.zoom * (isSelected ? 1.45f : 1.0f));
    }
    const GraphRect visible = view.GetVisible();
    const GraphNodeNote* hoveredNote = nullptr;
    for (const GraphGeometry::Node& shown : geometry.GetNodes())
    {
        const core::GraphNode* const node = graph.FindNode(shown.m_node);
        if (node == nullptr || !visible.Intersects(shown.m_rect))
        {
            continue;
        }
        const auto found = std::ranges::find(notes, shown.m_node, &GraphNodeNote::m_node);
        const GraphNodeNote* const note = found == notes.end() ? nullptr : &*found;
        DrawNode(canvas, document, geometry, *node, shown.m_rect, selection.Contains(shown.m_node), note, hoveredPin,
                 wireStart, shown.m_node == fieldsNode);
        if (note != nullptr && isHovered && shown.m_rect.Contains(point))
        {
            hoveredNote = note;
        }
    }
    if (wireStart && graph.FindNode(wireStart->m_node) != nullptr)
    {
        const ImVec2 pin = canvas.ToScreen(geometry.GetPin(*wireStart));
        const ImVec2 end = canvas.ToScreen(interaction.GetWireEnd());
        DrawWire(canvas, wireStart->m_isOutput ? pin : end, wireStart->m_isOutput ? end : pin,
                 Color(canvas.palette.graphSelection), kWireThickness * canvas.zoom);
    }
    if (const auto marquee = interaction.GetMarquee())
    {
        const ImVec2 a = canvas.ToScreen(marquee->m_min);
        const ImVec2 b = canvas.ToScreen(marquee->m_max);
        canvas.drawList.AddRectFilled(a, b, Color(canvas.palette.graphSelection, 0.12f));
        canvas.drawList.AddRect(a, b, Color(canvas.palette.graphSelection));
    }
    if (hoveredNote != nullptr && !interaction.IsBusy())
    {
        ImGui::SetTooltip("%s", hoveredNote->m_message.c_str());
    }
}

} // namespace reality::editor
