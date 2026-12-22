#include <RealityEditorUI/Widgets/Section.h>

#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>

#include <imgui_internal.h>

#include <algorithm>

namespace reality::editorui
{

// The header of the groups of the property panel of the previous editor of the author (C) Brayan Rivas.
bool SectionHeader(const char* label, Icon icon, bool isOpenByDefault)
{
    const EditorTheme& theme = EditorTheme::Get();
    const EditorPalette& palette = theme.GetPalette();
    const float gap = theme.GetMetrics().innerSpacingX;
    const ImGuiID id = ImGui::GetID(label);
    bool* const isOpen = ImGui::GetStateStorage()->GetBoolRef(id, isOpenByDefault);

    const float height = ImGui::GetFrameHeight();
    const float width = std::max(ImGui::GetContentRegionAvail().x, height);
    ImGui::PushID(label);
    if (ImGui::InvisibleButton("##Header", ImVec2(width, height)))
    {
        *isOpen = !*isOpen;
    }
    ImGui::PopID();

    if (ImGui::IsItemVisible())
    {
        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        ImDrawList& drawList = *ImGui::GetWindowDrawList();
        drawList.AddRectFilled(
            min, max, ImGui::GetColorU32(ImGui::IsItemHovered() ? palette.groupHeaderHovered : palette.groupHeaderBg));
        drawList.AddLine(ImVec2(min.x, max.y), max, ImGui::GetColorU32(palette.border));

        const FontScope font(FontRole::Strong);
        const float line = ImGui::GetTextLineHeight();
        const float top = min.y + (height - line) * 0.5f;
        float x = min.x + gap;
        DrawIcon(drawList, *isOpen ? Icon::ChevronDown : Icon::ChevronRight, ImVec2(x, top + line * 0.1f), line * 0.8f,
                 ImGui::GetColorU32(palette.textMuted));
        x += line + gap;
        if (icon != Icon::None)
        {
            DrawIcon(drawList, icon, ImVec2(x, top), line, ImGui::GetColorU32(palette.textMuted));
            x += line + gap;
        }
        drawList.PushClipRect(min, max, true);
        drawList.AddText(ImVec2(x, top), ImGui::GetColorU32(palette.text), label, ImGui::FindRenderedTextEnd(label));
        drawList.PopClipRect();
        const ImVec2 textPosition(x, top);
        ImGui::LogRenderedText(&textPosition, label, ImGui::FindRenderedTextEnd(label));
    }
    return *isOpen;
}

} // namespace reality::editorui
