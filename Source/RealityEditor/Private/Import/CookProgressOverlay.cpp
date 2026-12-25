// Adapted from ProgressOverlay of the previous editor of the author (C) Brayan Rivas.
#include <RealityEditor/Import/CookProgressOverlay.h>

#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace reality::editor
{

void CookProgressOverlay::Draw(const CookProgress& progress, ImVec2 position, ImVec2 size)
{
    if (!progress.m_isActive)
    {
        return;
    }
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const float scale = editorui::EditorTheme::Get().GetScale();
    const float padding = 12.0f * scale;
    const float line = ImGui::GetTextLineHeight();
    const float bar = 4.0f * scale;
    const std::string title = progress.m_total > 1
        ? progress.m_title + "  (" + std::to_string(progress.m_completed + 1) + "/" + std::to_string(progress.m_total) + ")"
        : progress.m_title;
    const float width = std::min(std::max(280.0f * scale, ImGui::CalcTextSize(title.c_str()).x + line + padding * 3.0f),
                                 std::max(size.x - padding * 2.0f, 1.0f));
    const float height = padding * 2.0f + line * 2.0f + padding + bar;
    const ImVec2 max(position.x + size.x - padding, position.y + size.y - padding);
    const ImVec2 min(max.x - width, max.y - height);

    ImDrawList& drawList = *ImGui::GetForegroundDrawList();
    const float rounding = ImGui::GetStyle().PopupRounding;
    drawList.AddRectFilled(min, max, ImGui::GetColorU32(ImGuiCol_PopupBg), rounding);
    drawList.AddRect(min, max, ImGui::GetColorU32(ImGuiCol_Border), rounding);
    drawList.PushClipRect(min, max, true);
    editorui::DrawIcon(drawList, editorui::Icon::Reset, ImVec2(min.x + padding, min.y + padding), line,
                       ImGui::GetColorU32(palette.accent));
    drawList.AddText(ImVec2(min.x + padding * 1.5f + line, min.y + padding), ImGui::GetColorU32(palette.text),
                     title.c_str());
    drawList.AddText(ImVec2(min.x + padding, min.y + padding + line + 4.0f * scale),
                     ImGui::GetColorU32(ImGuiCol_TextDisabled), progress.m_detail.c_str());
    drawList.PopClipRect();
    // The cooker does not say how far it is: a segment that moves.
    const float left = min.x + padding;
    const float length = max.x - padding - left;
    const float top = max.y - padding - bar;
    drawList.AddRectFilled(ImVec2(left, top), ImVec2(left + length, top + bar), ImGui::GetColorU32(ImGuiCol_FrameBg), bar);
    const float phase = static_cast<float>(std::fmod(ImGui::GetTime() * 0.65, 1.0));
    const float start = std::clamp(phase * 1.35f - 0.35f, 0.0f, 1.0f);
    const float end = std::clamp(phase * 1.35f + 0.03f, 0.0f, 1.0f);
    drawList.AddRectFilled(ImVec2(left + length * start, top), ImVec2(left + length * end, top + bar),
                           ImGui::GetColorU32(palette.accent), bar);
}

} // namespace reality::editor
