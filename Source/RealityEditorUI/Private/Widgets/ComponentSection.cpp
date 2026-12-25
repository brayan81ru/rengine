#include <RealityEditorUI/Widgets/ComponentSection.h>

#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>

namespace reality::editorui
{
namespace
{

constexpr float kButtonRatio = 0.68f; // Of the height of the header.

} // namespace

// The group header of the property panel of the previous editor of the author (C) Brayan Rivas.
ComponentSection ComponentSection::Draw(const Desc& desc)
{
    const EditorTheme& theme = EditorTheme::Get();
    const EditorPalette& palette = theme.GetPalette();
    const float gap = theme.GetMetrics().innerSpacingX;
    ComponentSection result;
    bool* const isOpen = ImGui::GetStateStorage()->GetBoolRef(ImGui::GetID(desc.label), true);

    const float height = ImGui::GetFrameHeight();
    const float width = std::max(ImGui::GetContentRegionAvail().x, height);
    const ImVec2 min = ImGui::GetCursorScreenPos();
    const ImVec2 max(min.x + width, min.y + height);
    ImGui::PushID(desc.label);
    const bool isPressed = ImGui::InvisibleButton("##Header", ImVec2(width, height));
    ImGui::PopID();
    const bool isHovered = ImGui::IsItemHovered();

    const float button = height * kButtonRatio;
    const ImVec2 resetMin(max.x - button - gap, min.y + (height - button) * 0.5f);
    const ImVec2 removeMin(desc.canReset ? resetMin.x - button - gap : resetMin.x, resetMin.y);
    const auto isOver = [button](const ImVec2& corner) {
        return ImGui::IsMouseHoveringRect(corner, ImVec2(corner.x + button, corner.y + button));
    };
    const bool isOverReset = desc.canReset && isHovered && isOver(resetMin);
    const bool isOverRemove = desc.canRemove && isHovered && isOver(removeMin);
    if (isPressed)
    {
        if (isOverReset)
        {
            result.isResetPressed = true;
        }
        else if (isOverRemove)
        {
            result.isRemovePressed = true;
        }
        else
        {
            *isOpen = !*isOpen;
        }
    }
    if (isOverReset)
    {
        ImGui::SetTooltip("Reset to defaults");
    }
    else if (isOverRemove)
    {
        ImGui::SetTooltip("Remove component");
    }
    else if (isHovered && desc.tooltip != nullptr && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
    {
        ImGui::SetTooltip("%s", desc.tooltip);
    }
    result.isOpen = *isOpen || desc.isForcedOpen;

    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    drawList.AddRectFilled(min, max,
                           ImGui::GetColorU32(isHovered ? palette.groupHeaderHovered : palette.groupHeaderBg));
    drawList.AddLine(ImVec2(min.x, max.y), max, ImGui::GetColorU32(palette.border));
    if (desc.canReset)
    {
        DrawIcon(drawList, Icon::Reset, resetMin, button,
                 ImGui::GetColorU32(isOverReset ? palette.accentHovered : palette.textMuted));
    }
    if (desc.canRemove)
    {
        DrawIcon(drawList, Icon::Trash, removeMin, button,
                 ImGui::GetColorU32(isOverRemove ? palette.error : palette.textMuted));
    }

    const FontScope font(FontRole::Strong);
    const float line = ImGui::GetTextLineHeight();
    const float top = min.y + (height - line) * 0.5f;
    float x = min.x + gap;
    DrawIcon(drawList, result.isOpen ? Icon::ChevronDown : Icon::ChevronRight, ImVec2(x, top + line * 0.1f),
             line * 0.8f, ImGui::GetColorU32(palette.textMuted));
    x += line + gap;
    if (desc.icon != Icon::None)
    {
        DrawIcon(drawList, desc.icon, ImVec2(x, top), line, ImGui::GetColorU32(palette.textMuted));
        x += line + gap;
    }
    const float end = desc.canRemove ? removeMin.x : desc.canReset ? resetMin.x : max.x;
    drawList.PushClipRect(min, ImVec2(end - gap, max.y), true);
    drawList.AddText(ImVec2(x, top), ImGui::GetColorU32(palette.text), desc.label,
                     ImGui::FindRenderedTextEnd(desc.label));
    drawList.PopClipRect();
    return result;
}

} // namespace reality::editorui
