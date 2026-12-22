#include <RealityEditorUI/Widgets/IconButton.h>

#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>

#include <imgui_internal.h>

namespace reality::editorui
{
namespace
{

// The proportions of the previous editor of the author (C) Brayan Rivas.
constexpr float kContentPadding = 0.20f; // Of the side of a square button.
constexpr float kLabelIcon = 0.64f; // Of the height of a button with a label.
constexpr float kLabelPadding = 0.35f;

void ShowTooltip(const char* tooltip)
{
    if (tooltip != nullptr && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
    {
        ImGui::SetTooltip("%s", tooltip);
    }
}

void FillItem(const ImVec4& color)
{
    ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                                              ImGui::GetColorU32(color),
                                              EditorTheme::Get().GetMetrics().frameRounding);
}

} // namespace

bool IconButton(const char* id, Icon icon, const char* tooltip, bool isActive, float size)
{
    const float side = size > 0.0f ? size : ImGui::GetFrameHeight();
    ImGui::PushID(id);
    const bool isPressed = ImGui::InvisibleButton("##IconButton", ImVec2(side, side));
    ImGui::PopID();

    const EditorPalette& palette = EditorTheme::Get().GetPalette();
    const bool isHovered = ImGui::IsItemHovered();
    if (isActive || isHovered)
    {
        FillItem(isActive ? palette.toggleActiveBg : palette.headerHovered);
    }
    const ImVec2 min = ImGui::GetItemRectMin();
    const float padding = side * kContentPadding;
    DrawIcon(*ImGui::GetWindowDrawList(), icon, ImVec2(min.x + padding, min.y + padding), side - padding * 2.0f,
             ImGui::GetColorU32(isActive ? palette.toggleActiveContent : palette.iconTint));
    ShowTooltip(tooltip);
    return isPressed;
}

bool IconTextButton(const char* id, Icon icon, const char* label, const char* tooltip, bool isActive,
                    ButtonStyle style)
{
    const EditorTheme& theme = EditorTheme::Get();
    const EditorPalette& palette = theme.GetPalette();
    const float spacing = theme.GetMetrics().innerSpacingX;
    const float height = ImGui::GetFrameHeight();
    const float side = height * kLabelIcon;
    const float padding = height * kLabelPadding;
    const ImVec2 textSize = ImGui::CalcTextSize(label, nullptr, true);

    ImGui::PushID(id);
    const bool isPressed =
        ImGui::InvisibleButton("##IconTextButton", ImVec2(padding * 2.0f + side + spacing + textSize.x, height));
    ImGui::PopID();

    const bool isHovered = ImGui::IsItemHovered();
    // The solid colors mark an action that matters; a toggle that is on stays quiet.
    ImVec4 foreground = palette.text;
    if (style != ButtonStyle::Normal)
    {
        const ImVec4 solid = style == ButtonStyle::Danger ? palette.error : palette.accent;
        FillItem(isHovered && style == ButtonStyle::Primary ? palette.accentHovered : solid);
        foreground = palette.textOnAccent;
    }
    else if (isActive)
    {
        FillItem(palette.toggleActiveBg);
        foreground = palette.toggleActiveContent;
    }
    else if (isHovered)
    {
        FillItem(palette.headerHovered);
    }
    const ImVec2 min = ImGui::GetItemRectMin();
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    DrawIcon(drawList, icon, ImVec2(min.x + padding, min.y + (height - side) * 0.5f), side,
             ImGui::GetColorU32(foreground));
    drawList.AddText(ImVec2(min.x + padding + side + spacing, min.y + (height - textSize.y) * 0.5f),
                     ImGui::GetColorU32(foreground), label, ImGui::FindRenderedTextEnd(label));
    ShowTooltip(tooltip);
    return isPressed;
}

} // namespace reality::editorui
