#include <RealityEditorUI/Widgets/Button.h>

#include <RealityEditorUI/Theme/EditorTheme.h>

namespace reality::editorui
{

// The styles of the previous editor of the author (C) Brayan Rivas.
bool Button(const char* label, ButtonStyle style, ImVec2 size)
{
    if (style == ButtonStyle::Normal)
    {
        return ImGui::Button(label, size);
    }
    const EditorPalette& palette = EditorTheme::Get().GetPalette();
    ImVec4 color = palette.accent;
    ImVec4 hovered = palette.accentHovered;
    ImVec4 active = palette.accentActive;
    if (style == ButtonStyle::Danger)
    {
        hovered = palette.error;
        color = ImVec4(hovered.x, hovered.y, hovered.z, 0.82f);
        active = ImVec4(hovered.x * 0.8f, hovered.y * 0.8f, hovered.z * 0.8f, 1.0f);
    }
    ImGui::PushStyleColor(ImGuiCol_Button, color);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hovered);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, active);
    ImGui::PushStyleColor(ImGuiCol_Text, palette.textOnAccent);
    const bool isPressed = ImGui::Button(label, size);
    ImGui::PopStyleColor(4);
    return isPressed;
}

} // namespace reality::editorui
