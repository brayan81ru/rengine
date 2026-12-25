#include <RealityEditorUI/Widgets/PropertyRow.h>

#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>

namespace reality::editorui
{
namespace
{

// The label column of the property panel of the previous editor of the author (C) Brayan Rivas. Without scale.
constexpr float kLabelRatio = 0.3f; // The vectors need the room for their three numbers.
constexpr float kLabelMinimum = 90.0f;
constexpr float kLabelMaximum = 180.0f;
constexpr float kResetIconRatio = 0.82f; // Of the height of a line.

} // namespace

PropertyRow::PropertyRow(const Desc& desc)
    : m_isModified(desc.isModified)
    , m_isEnabled(desc.isEnabled)
{
    const EditorTheme& theme = EditorTheme::Get();
    const ImGuiStyle& style = ImGui::GetStyle();
    ImGui::PushID(desc.label);

    const float available = ImGui::GetContentRegionAvail().x;
    const float resetWidth = ImGui::GetFrameHeight();
    const float labelWidth = std::clamp(available * kLabelRatio, kLabelMinimum * theme.GetScale(),
                                        kLabelMaximum * theme.GetScale());
    const float indent = static_cast<float>(desc.depth) * theme.GetMetrics().indentSpacing;
    m_resetX = ImGui::GetCursorPosX() + available - resetWidth;

    const ImVec2 start = ImGui::GetCursorScreenPos();
    const float height = ImGui::GetFrameHeight();
    ImGui::Dummy(ImVec2(labelWidth, height));
    const bool isHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal);
    if (isHovered && desc.tooltip != nullptr && desc.tooltip[0] != '\0')
    {
        ImGui::SetTooltip("%s", desc.tooltip);
    }
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const ImVec2 text(start.x + indent, start.y + style.FramePadding.y);
    drawList.PushClipRect(start, ImVec2(start.x + labelWidth, start.y + height), true);
    drawList.AddText(text, ImGui::GetColorU32(desc.isEnabled ? ImGuiCol_Text : ImGuiCol_TextDisabled), desc.label,
                     ImGui::FindRenderedTextEnd(desc.label));
    drawList.PopClipRect();
    const float split = start.x + labelWidth + style.ItemSpacing.x * 0.5f;
    drawList.AddLine(ImVec2(split, start.y - style.ItemSpacing.y * 0.5f),
                     ImVec2(split, start.y + height + style.ItemSpacing.y * 0.5f),
                     ImGui::GetColorU32(theme.GetPalette().gridLine));

    ImGui::SameLine();
    ImGui::BeginDisabled(!desc.isEnabled);
    ImGui::BeginGroup();
    ImGui::PushItemWidth(std::max(available - labelWidth - resetWidth - style.ItemSpacing.x * 2.0f, 1.0f));
}

PropertyRow::~PropertyRow()
{
    End();
}

bool PropertyRow::End()
{
    if (!m_isOpen)
    {
        return false;
    }
    m_isOpen = false;
    ImGui::PopItemWidth();
    ImGui::EndGroup();
    ImGui::EndDisabled();

    const EditorTheme& theme = EditorTheme::Get();
    const EditorPalette& palette = theme.GetPalette();
    const ImGuiStyle& style = ImGui::GetStyle();
    const float bottom = ImGui::GetItemRectMax().y;

    ImGui::SameLine();
    ImGui::SetCursorPosX(m_resetX);
    const float height = ImGui::GetFrameHeight();
    bool isPressed = false;
    if (m_isModified && m_isEnabled)
    {
        ImGui::PushItemFlag(ImGuiItemFlags_NoTabStop, true);
        isPressed = ImGui::InvisibleButton("##ResetValue", ImVec2(height, height));
        ImGui::PopItemFlag();
        const bool isHovered = ImGui::IsItemHovered();
        ImDrawList& drawList = *ImGui::GetWindowDrawList();
        const ImVec2 min = ImGui::GetItemRectMin();
        if (isHovered)
        {
            drawList.AddRectFilled(min, ImGui::GetItemRectMax(), ImGui::GetColorU32(palette.frameBgHovered),
                                   style.FrameRounding);
            ImGui::SetTooltip("Reset to default");
        }
        const float size = ImGui::GetTextLineHeight() * kResetIconRatio;
        DrawIcon(drawList, Icon::Reset, ImVec2(min.x + (height - size) * 0.5f, min.y + (height - size) * 0.5f), size,
                 ImGui::GetColorU32(isHovered ? palette.accentHovered : palette.propertyModified));
    }
    else
    {
        ImGui::Dummy(ImVec2(height, height));
    }
    const float line = std::max(bottom, ImGui::GetItemRectMax().y) + style.ItemSpacing.y * 0.5f;
    const ImVec2 window = ImGui::GetWindowPos();
    ImGui::GetWindowDrawList()->AddLine(ImVec2(window.x + style.WindowPadding.x, line),
                                        ImVec2(window.x + ImGui::GetWindowContentRegionMax().x, line),
                                        ImGui::GetColorU32(palette.gridLine));
    ImGui::PopID();
    return isPressed;
}

} // namespace reality::editorui
