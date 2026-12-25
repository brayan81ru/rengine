#include <RealityEditor/Panels/PlaceholderPanel.h>

#include <RealityEditorUI/Theme/EditorTheme.h>

#include <imgui.h>

namespace reality::editor
{

void PlaceholderPanel::Draw(const char* text)
{
    ImGui::PushStyleColor(ImGuiCol_Text, editorui::EditorTheme::Get().GetPalette().textMuted);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

} // namespace reality::editor
