#include <RealityEditorUI/Widgets/Badge.h>

#include <RealityEditorUI/Theme/EditorTheme.h>

namespace reality::editorui
{

// The badge of the previous editor of the author (C) Brayan Rivas.
void Badge(const char* text, const ImVec4& color)
{
    const EditorMetrics& metrics = EditorTheme::Get().GetMetrics();
    const ImVec2 textSize = ImGui::CalcTextSize(text);
    const ImVec2 position = ImGui::GetCursorScreenPos();
    const ImVec2 size(textSize.x + metrics.badgePaddingX * 2.0f, textSize.y + metrics.badgePaddingY * 2.0f);
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    drawList.AddRectFilled(position, ImVec2(position.x + size.x, position.y + size.y),
                           ImGui::GetColorU32(ImVec4(color.x, color.y, color.z, 0.16f)), metrics.badgeRounding);
    drawList.AddText(ImVec2(position.x + metrics.badgePaddingX, position.y + metrics.badgePaddingY),
                     ImGui::GetColorU32(color), text);
    ImGui::Dummy(size);
}

} // namespace reality::editorui
