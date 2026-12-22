#include "FieldDrawing.h"

namespace reality::editorui
{

// Ported from the previous editor of the author (C) Brayan Rivas, whose values start at the left of their field.
void DrawFieldText(ImDrawList& drawList, ImVec2 min, ImVec2 max, const char* text)
{
    const float y = min.y + (max.y - min.y - ImGui::GetTextLineHeight()) * 0.5f;
    drawList.PushClipRect(min, max, true);
    drawList.AddText(ImVec2(min.x + ImGui::GetStyle().FramePadding.x, y), ImGui::GetColorU32(ImGuiCol_Text), text);
    drawList.PopClipRect();
}

} // namespace reality::editorui
